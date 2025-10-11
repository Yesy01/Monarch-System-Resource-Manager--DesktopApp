#include "platform_adapter.h"
#include <QProcess>
#include <QTextStream>
#include <QRegularExpression>
#include <signal.h>
#include <errno.h>

#if defined(Q_OS_MAC)
  #include <sys/sysctl.h>
  #include <mach/mach_host.h>
  #include <mach/mach.h>
  #include <unistd.h>
#elif defined(Q_OS_LINUX)
  #include <unistd.h>
  #include <fstream>
  #include <string>
#elif defined(Q_OS_WIN)
  #include <windows.h>
#endif

// ---------------------- macOS helpers ----------------------
#if defined(Q_OS_MAC)
bool PlatformAdapter::readCpuTicks(CpuTicks& out) const {
    host_cpu_load_info_data_t info{};
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    kern_return_t kr = host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO,
                                       reinterpret_cast<host_info_t>(&info), &count);
    if (kr != KERN_SUCCESS) return false;
    out.user = info.cpu_ticks[CPU_STATE_USER];
    out.sys  = info.cpu_ticks[CPU_STATE_SYSTEM];
    out.idle = info.cpu_ticks[CPU_STATE_IDLE];
    out.nice = info.cpu_ticks[CPU_STATE_NICE];
    return true;
}
#endif

// ---------------------- Linux helpers ----------------------
#if defined(Q_OS_LINUX)
static bool parseProcStat(PlatformAdapter::CpuTicks& t) {
    std::ifstream f("/proc/stat");
    if (!f.is_open()) return false;
    // first line: cpu  user nice system idle iowait irq softirq steal ...
    std::string cpu;
    f >> cpu >> t.user >> t.nice >> t.sys >> t.idle >> t.iowait >> t.irq >> t.softirq >> t.steal;
    return cpu == "cpu";
}
bool PlatformAdapter::readCpuTicks(CpuTicks& out) const {
    return parseProcStat(out);
}
#endif

// ---------------------- pollMetrics (all platforms) ----------------------
SystemMetrics PlatformAdapter::pollMetrics() {
    SystemMetrics m{};
    m.timestamp = QDateTime::currentDateTime();

#if defined(Q_OS_MAC)
    // CPU via host tick deltas
    CpuTicks cur{};
    if (readCpuTicks(cur)) {
        double cpuPct = 0.0;
        if (havePrev_) {
            const quint64 dUser = cur.user - prev_.user;
            const quint64 dSys  = cur.sys  - prev_.sys;
            const quint64 dIdle = cur.idle - prev_.idle;
            const quint64 dNice = cur.nice - prev_.nice;
            const quint64 used  = dUser + dSys + dNice;
            const quint64 tot   = used + dIdle;
            if (tot > 0) cpuPct = (double)used / (double)tot * 100.0;
        }
        prev_ = cur; havePrev_ = true;
        m.cpuPercent = qBound(0.0, cpuPct, 100.0);
    }
    // Memory totals/used
    uint64_t memsize = 0; size_t len = sizeof(memsize);
    sysctlbyname("hw.memsize", &memsize, &len, nullptr, 0);
    m.memTotal = memsize;

    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_statistics64_data_t vmstat{};
    host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vmstat, &count);
    uint64_t pageSize = 0; len = sizeof(pageSize);
    sysctlbyname("hw.pagesize", &pageSize, &len, nullptr, 0);
    uint64_t active = vmstat.active_count + vmstat.inactive_count + vmstat.wire_count;
    uint64_t usedBytes = active * pageSize;
    if (usedBytes > memsize) usedBytes = memsize;
    m.memUsed = usedBytes;

#elif defined(Q_OS_LINUX)
    // CPU via /proc/stat deltas
    CpuTicks cur{};
    if (readCpuTicks(cur)) {
        double cpuPct = 0.0;
        if (havePrev_) {
            const quint64 idleNow = cur.idle + cur.iowait;
            const quint64 idlePrev = prev_.idle + prev_.iowait;
            const quint64 nonIdleNow = cur.user + cur.nice + cur.sys + cur.irq + cur.softirq + cur.steal;
            const quint64 nonIdlePrev = prev_.user + prev_.nice + prev_.sys + prev_.irq + prev_.softirq + prev_.steal;
            const quint64 dTotal = (idleNow + nonIdleNow) - (idlePrev + nonIdlePrev);
            const quint64 dIdle  = idleNow - idlePrev;
            if (dTotal > 0) cpuPct = (double)(dTotal - dIdle) / (double)dTotal * 100.0;
        }
        prev_ = cur; havePrev_ = true;
        m.cpuPercent = qBound(0.0, cpuPct, 100.0);
    }
    // Memory via /proc/meminfo
    std::ifstream mf("/proc/meminfo");
    quint64 memTotalKB=0, memAvailKB=0;
    if (mf.is_open()) {
        std::string key; quint64 val; std::string kb;
        while (mf >> key >> val >> kb) {
            if (key == "MemTotal:") memTotalKB = val;
            else if (key == "MemAvailable:") memAvailKB = val;
        }
    }
    m.memTotal = memTotalKB * 1024ULL;
    m.memUsed  = (memAvailKB>0 && memTotalKB>0) ? (m.memTotal - memAvailKB*1024ULL) : 0;

#elif defined(Q_OS_WIN)
    // CPU via PowerShell (1-second sample)
    {
        QProcess p; 
        p.start("powershell", {"-NoProfile","-Command",
            "(Get-Counter '\\Processor(_Total)\\% Processor Time' -SampleInterval 1 -MaxSamples 1).CounterSamples.CookedValue"});
        p.waitForFinished(3000);
        const auto out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        bool ok=false; double v = out.toDouble(&ok);
        m.cpuPercent = ok ? qBound(0.0, v, 100.0) : 0.0;
    }
    // Memory via CIM
    {
        QProcess p;
        p.start("powershell", {"-NoProfile","-Command",
            "(Get-CimInstance Win32_OperatingSystem | Select-Object -Expand TotalVisibleMemorySize);"
            "(Get-CimInstance Win32_OperatingSystem | Select-Object -Expand FreePhysicalMemory)"});
        p.waitForFinished(3000);
        const auto lines = QString::fromUtf8(p.readAllStandardOutput()).split(QRegularExpression("[\\r\\n]+"), Qt::SkipEmptyParts);
        if (lines.size() >= 2) {
            bool ok1=false, ok2=false;
            quint64 totalKB = lines[0].toULongLong(&ok1);
            quint64 freeKB  = lines[1].toULongLong(&ok2);
            if (ok1 && ok2) {
                m.memTotal = totalKB * 1024ULL;
                m.memUsed  = (totalKB - freeKB) * 1024ULL;
            }
        }
    }
#else
    m.cpuPercent = 0.0; m.memUsed = 0; m.memTotal = 0;
#endif
    return m;
}

// ---------------------- listProcesses ----------------------
QVector<ProcessInfo> PlatformAdapter::listProcesses() const {
    QVector<ProcessInfo> out;
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    // Use ps for both macOS and Linux
    QProcess ps;
    ps.start("/bin/ps", {"-axo", "pid,pcpu,rss,comm"});
    if (!ps.waitForFinished(1500)) return out;
    QTextStream ts(ps.readAllStandardOutput());
    QString header = ts.readLine(); // skip
    while (!ts.atEnd()) {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty()) continue;
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 4) continue;
        bool okPid=false, okCpu=false, okRss=false;
        qint64 pid = parts[0].toLongLong(&okPid);
        double cpu = parts[1].toDouble(&okCpu);
        quint64 rssKB = parts[2].toULongLong(&okRss);
        QString name = parts.mid(3).join(" ");
        if (okPid && okCpu && okRss) {
            out.push_back(ProcessInfo{pid, name, cpu, rssKB*1024ULL});
        }
    }
#elif defined(Q_OS_WIN)
    // Use PowerShell Get-Process; CPU column is seconds since start (not %). We'll set cpuPercent=0.0 for now.
    QProcess p;
    p.start("powershell", {"-NoProfile","-Command",
        "Get-Process | Select-Object Id,ProcessName,WS | Format-Table -HideTableHeaders"});
    if (!p.waitForFinished(3000)) return out;
    QTextStream ts(p.readAllStandardOutput());
    while (!ts.atEnd()) {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty()) continue;
        // The output has columns with spaces; split by whitespace and rejoin tail as name.
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 3) continue;
        bool okPid=false, okWs=false;
        qint64 pid = parts[0].toLongLong(&okPid);
        // Name might be words; WS is the last column
        quint64 ws = parts.last().toULongLong(&okWs);
        QString name = parts.mid(1, parts.size()-2).join(" ");
        if (okPid && okWs) {
            out.push_back(ProcessInfo{pid, name, 0.0, ws}); // cpuPercent placeholder
        }
    }
#endif
    return out;
}

// ---------------------- termination / existence ----------------------
bool PlatformAdapter::terminateProcess(qint64 pid, bool force) {
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    int sig = force ? SIGKILL : SIGTERM;
    return (::kill((pid_t)pid, sig) == 0);
#elif defined(Q_OS_WIN)
    QProcess p;
    if (force) p.start("taskkill", {"/PID", QString::number(pid), "/T", "/F"});
    else       p.start("taskkill", {"/PID", QString::number(pid)});
    p.waitForFinished(3000);
    return (p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0);
#else
    Q_UNUSED(pid); Q_UNUSED(force);
    return false;
#endif
}

bool PlatformAdapter::processExists(qint64 pid) const {
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    if (::kill((pid_t)pid, 0) == 0) return true;
    return (errno == EPERM);
#elif defined(Q_OS_WIN)
    QProcess p; 
    p.start("tasklist", {"/FI", QString("PID eq %1").arg(pid)});
    p.waitForFinished(2000);
    const QString out = QString::fromUtf8(p.readAllStandardOutput());
    return out.contains(QString::number(pid));
#else
    Q_UNUSED(pid);
    return false;
#endif
}
