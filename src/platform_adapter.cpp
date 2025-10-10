// platform_adapter.cpp (top)
#include "platform_adapter.h"
#include <QProcess>
#include <QTextStream>
#include <QRegularExpression>
#include <signal.h>
#include <errno.h>

#ifdef __APPLE__
#include <sys/sysctl.h>
#include <mach/mach_host.h>
#include <mach/mach.h>
#include <unistd.h>
#endif

#ifdef __APPLE__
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

SystemMetrics PlatformAdapter::pollMetrics() {
    SystemMetrics m;
    m.timestamp = QDateTime::currentDateTime();

#ifdef __APPLE__
    // --- Accurate CPU via tick deltas ---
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
            if (tot > 0) cpuPct = (static_cast<double>(used) / static_cast<double>(tot)) * 100.0;
        }
        prev_ = cur;
        havePrev_ = true;
        m.cpuPercent = qBound(0.0, cpuPct, 100.0);
    } else {
        m.cpuPercent = 0.0; // fallback if host_statistics fails
    }

    // --- Memory (unchanged) ---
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
#else
    m.cpuPercent = 0.0;
    m.memUsed = 0;
    m.memTotal = 0;
#endif
    return m;
}


QVector<ProcessInfo> PlatformAdapter::listProcesses()
{
    QVector<ProcessInfo> out;
#ifdef __APPLE__
    // Use 'ps' for a fast bootstrap; replace with libproc later as per plan.
    // Columns: PID, %CPU, RSS(KB), COMMAND
    QProcess ps;
    ps.start("/bin/ps", {"-axo", "pid,pcpu,rss,comm"});
    if (!ps.waitForFinished(1500))
        return out;
    QTextStream ts(ps.readAllStandardOutput());
    QString header = ts.readLine(); // skip header
    while (!ts.atEnd())
    {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty())
            continue;
        // Split on whitespace, last field (comm) may have spaces -> handle carefully
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 4)
            continue;
        bool okPid = false, okCpu = false, okRss = false;
        qint64 pid = parts[0].toLongLong(&okPid);
        double cpu = parts[1].toDouble(&okCpu);
        // RSS in KB from ps
        quint64 rssKB = parts[2].toULongLong(&okRss);
        QString name = parts.mid(3).join(" ");
        if (okPid && okCpu && okRss)
        {
            ProcessInfo p;
            p.pid = pid;
            p.name = name;
            p.cpuPercent = cpu;
            p.memoryBytes = rssKB * 1024ULL;
            out.push_back(p);
        }
    }
#endif
    return out;
}

bool PlatformAdapter::processExists(qint64 pid) const {
#ifdef __APPLE__
    // kill(pid, 0) checks for existence/permissions without sending a signal
    if (::kill((pid_t)pid, 0) == 0) return true;
    return (errno == EPERM); // exists but we lack permission
#else
    Q_UNUSED(pid);
    return false;
#endif
}


bool PlatformAdapter::terminateProcess(qint64 pid, bool force) {
#ifdef __APPLE__
    int sig = force ? SIGKILL : SIGTERM;
    return (::kill((pid_t)pid, sig) == 0);
#else
    Q_UNUSED(pid); Q_UNUSED(force);
    return false;
#endif
}
