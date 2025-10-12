#include "platform_adapter.h"
#include <QProcess>
#include <QTextStream>
#include <QRegularExpression>
#include <signal.h>
#include <errno.h>
#include <algorithm>
#include <utility>
#include <vector>

PlatformAdapter::PlatformAdapter()
{
    lastTick_.start();
}

#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
#include <ifaddrs.h>
#include <net/if.h>
#endif

#if defined(Q_OS_MAC)
#include <sys/sysctl.h>
#include <mach/mach_host.h>
#include <mach/mach.h>
#include <unistd.h>
#include <sys/mount.h>
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#include <fstream>
#include <string>
#elif defined(Q_OS_WIN)
#include <windows.h>
#endif

// ====================== helpers (forward / defs) ======================
namespace
{

// Network bytes aggregator (macOS & Linux)
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    void sumIfBytes(quint64 &rx, quint64 &tx)
    {
        rx = tx = 0;
        ifaddrs *ifs = nullptr;
        if (getifaddrs(&ifs) == 0)
        {
            for (auto *it = ifs; it; it = it->ifa_next)
            {
                if (!it->ifa_addr)
                    continue;
                if (!(it->ifa_flags & IFF_UP))
                    continue;
                if (it->ifa_flags & IFF_LOOPBACK)
                    continue;
#if defined(Q_OS_MAC)
                if (auto *data = reinterpret_cast<if_data *>(it->ifa_data))
                {
                    rx += data->ifi_ibytes;
                    tx += data->ifi_obytes;
                }
#else
                // On Linux, ifa_data is usually null; /sys/class/net is the robust path.
                // For simplicity, we leave Linux RX/TX as zeros here (keeps build portable).
                Q_UNUSED(it);
#endif
            }
            freeifaddrs(ifs);
        }
    }
#endif

#if defined(Q_OS_MAC)
    bool readVmStats(vm_statistics64_data_t &out)
    {
        mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
        return host_statistics64(mach_host_self(), HOST_VM_INFO64,
                                 reinterpret_cast<host_info64_t>(&out), &count) == KERN_SUCCESS;
    }
#endif

} // anonymous namespace

// ====================== macOS CPU tick helper ======================
#if defined(Q_OS_MAC)
bool PlatformAdapter::readCpuTicks(CpuTicks &out) const
{
    host_cpu_load_info_data_t info{};
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    kern_return_t kr = host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO,
                                       reinterpret_cast<host_info_t>(&info), &count);
    if (kr != KERN_SUCCESS)
        return false;
    out.user = info.cpu_ticks[CPU_STATE_USER];
    out.sys = info.cpu_ticks[CPU_STATE_SYSTEM];
    out.idle = info.cpu_ticks[CPU_STATE_IDLE];
    out.nice = info.cpu_ticks[CPU_STATE_NICE];
    return true;
}
#endif

// ====================== Linux CPU tick helper ======================
#if defined(Q_OS_LINUX)
static bool parseProcStat(PlatformAdapter::CpuTicks &t)
{
    std::ifstream f("/proc/stat");
    if (!f.is_open())
        return false;
    // first line: cpu  user nice system idle iowait irq softirq steal ...
    std::string cpu;
    f >> cpu >> t.user >> t.nice >> t.sys >> t.idle >> t.iowait >> t.irq >> t.softirq >> t.steal;
    return cpu == "cpu";
}
bool PlatformAdapter::readCpuTicks(CpuTicks &out) const
{
    return parseProcStat(out);
}
#endif

#if !defined(Q_OS_MAC) && !defined(Q_OS_LINUX)
bool PlatformAdapter::readCpuTicks(CpuTicks &out) const
{
    Q_UNUSED(out);
    return false;
}
#endif

// ====================== pollMetrics (all platforms) ======================
SystemMetrics PlatformAdapter::pollMetrics()
{
    SystemMetrics m{};
    m.timestamp = QDateTime::currentDateTime();

#if defined(Q_OS_MAC)
    // ---- CPU (tick deltas)
    CpuTicks cur{};
    if (readCpuTicks(cur))
    {
        double cpuPct = 0.0;
        if (havePrev_)
        {
            const quint64 dUser = cur.user - prev_.user;
            const quint64 dSys = cur.sys - prev_.sys;
            const quint64 dIdle = cur.idle - prev_.idle;
            const quint64 dNice = cur.nice - prev_.nice;
            const quint64 used = dUser + dSys + dNice;
            const quint64 tot = used + dIdle;
            if (tot > 0)
                cpuPct = static_cast<double>(used) / static_cast<double>(tot) * 100.0;
        }
        prev_ = cur;
        havePrev_ = true;
        m.cpuPercent = qBound(0.0, cpuPct, 100.0);
    }

    // ---- Memory
    uint64_t memsize = 0;
    size_t len = sizeof(memsize);
    sysctlbyname("hw.memsize", &memsize, &len, nullptr, 0);
    m.memTotal = memsize;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_statistics64_data_t vmstat{};
    host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vmstat, &count);
    uint64_t pageSize = 0;
    len = sizeof(pageSize);
    sysctlbyname("hw.pagesize", &pageSize, &len, nullptr, 0);
    uint64_t active = vmstat.active_count + vmstat.inactive_count + vmstat.wire_count;
    uint64_t usedBytes = active * pageSize;
    if (usedBytes > memsize)
        usedBytes = memsize;
    m.memUsed = usedBytes;

#elif defined(Q_OS_LINUX)
    // ---- CPU
    CpuTicks cur{};
    if (readCpuTicks(cur))
    {
        double cpuPct = 0.0;
        if (havePrev_)
        {
            const quint64 idleNow = cur.idle + cur.iowait;
            const quint64 idlePrev = prev_.idle + prev_.iowait;
            const quint64 nonIdleNow = cur.user + cur.nice + cur.sys + cur.irq + cur.softirq + cur.steal;
            const quint64 nonIdlePrev = prev_.user + prev_.nice + prev_.sys + prev_.irq + prev_.softirq + prev_.steal;
            const quint64 dTotal = (idleNow + nonIdleNow) - (idlePrev + nonIdlePrev);
            const quint64 dIdle = idleNow - idlePrev;
            if (dTotal > 0)
                cpuPct = static_cast<double>(dTotal - dIdle) / static_cast<double>(dTotal) * 100.0;
        }
        prev_ = cur;
        havePrev_ = true;
        m.cpuPercent = qBound(0.0, cpuPct, 100.0);
    }

    // ---- Memory
    std::ifstream mf("/proc/meminfo");
    quint64 memTotalKB = 0, memAvailKB = 0;
    if (mf.is_open())
    {
        std::string key;
        quint64 val;
        std::string kb;
        while (mf >> key >> val >> kb)
        {
            if (key == "MemTotal:")
            {
                memTotalKB = val;
            }
            else if (key == "MemAvailable:")
            {
                memAvailKB = val;
            }
        }
    }
    m.memTotal = memTotalKB * 1024ULL;
    m.memUsed = (memAvailKB > 0 && memTotalKB > 0) ? (m.memTotal - memAvailKB * 1024ULL) : 0;

#elif defined(Q_OS_WIN)
    // ---- CPU (1s sample)
    {
        QProcess p;
        p.start("powershell", {"-NoProfile",
                               "-Command",
                               "(Get-Counter '\\Processor(_Total)\\% Processor Time' -SampleInterval 1 -MaxSamples 1).CounterSamples.CookedValue"});
        p.waitForFinished(3000);
        const auto out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        bool ok = false;
        double v = out.toDouble(&ok);
        m.cpuPercent = ok ? qBound(0.0, v, 100.0) : 0.0;
    }
    // ---- Memory
    {
        QProcess p;
        p.start("powershell",
                {"-NoProfile",
                 "-Command",
                 "(Get-CimInstance Win32_OperatingSystem | Select-Object -Expand TotalVisibleMemorySize);"
                 "(Get-CimInstance Win32_OperatingSystem | Select-Object -Expand FreePhysicalMemory)"});
        p.waitForFinished(3000);
        const auto lines = QString::fromUtf8(p.readAllStandardOutput())
                               .split(QRegularExpression("[\\r\\n]+"), Qt::SkipEmptyParts);
        if (lines.size() >= 2)
        {
            bool ok1 = false, ok2 = false;
            quint64 totalKB = lines[0].toULongLong(&ok1);
            quint64 freeKB = lines[1].toULongLong(&ok2);
            if (ok1 && ok2)
            {
                m.memTotal = totalKB * 1024ULL;
                m.memUsed = (totalKB - freeKB) * 1024ULL;
            }
        }
    }
#else
    m.cpuPercent = 0.0;
    m.memUsed = 0;
    m.memTotal = 0;
#endif

    double intervalSecs = 1.0;
    if (!lastTick_.isValid())
    {
        lastTick_.start();
    }
    else
    {
        intervalSecs = std::max<qint64>(1, lastTick_.elapsed()) / 1000.0;
    }
    lastIntervalSecs_ = intervalSecs;

#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    // --- NEW: enrich snapshot without breaking aggregates ---
    // Per-core CPU
    QVector<double> perCore;
    if (readCpuPerCore(perCore))
    {
        m.cpuPerCore = std::move(perCore);
    }

    // Swap
    quint64 su = 0, st = 0;
    if (readSwap(su, st))
    {
        m.swapUsed = su;
        m.swapTotal = st;
    }

    // Per-interface network (and recompute aggregate if you like)
    QVector<NetStat> nets;
    if (readNets(nets))
    {
        m.nets = std::move(nets);
        double totalKB = 0.0;
        for (const auto &n : m.nets)
            totalKB += (n.rxKBps + n.txKBps);
        if (totalKB > 0.0)
            m.netKBps = totalKB; // keeps legacy netKBps in sync
    }

    // Per-device disks (and recompute aggregate if you like)
    QVector<DiskStat> disks;
    if (readDisks(disks))
    {
        m.disks = std::move(disks);
        double totalKB = 0.0;
        for (const auto &d : m.disks)
            totalKB += (d.rKBps + d.wKBps);
        if (totalKB > 0.0)
            m.diskKBps = totalKB; // keeps legacy diskKBps in sync
    }
#endif

    // Fallback aggregate network rate if no per-interface data available
    if (m.nets.isEmpty() || m.netKBps <= 0.0)
    {
#if defined(Q_OS_MAC)
        quint64 rx = 0, tx = 0;
        sumIfBytes(rx, tx);
        const QString key = QStringLiteral("_total");
        const QPair<quint64, quint64> prev = prevIfBytes_.value(key, QPair<quint64, quint64>(rx, tx));
        const qint64 dRx = static_cast<qint64>(rx) - static_cast<qint64>(prev.first);
        const qint64 dTx = static_cast<qint64>(tx) - static_cast<qint64>(prev.second);
        double netKBps = (dRx + dTx) / intervalSecs / 1024.0;
        if (netKBps < 0.0)
        {
            netKBps = 0.0;
        }
        m.netKBps = netKBps;
        prevIfBytes_[key] = QPair<quint64, quint64>(rx, tx);
#elif defined(Q_OS_LINUX)
        Q_UNUSED(intervalSecs);
        m.netKBps = 0.0; // TODO: implement /sys/class/net parsing with prevIfBytes_
#else
        Q_UNUSED(intervalSecs);
        m.netKBps = 0.0;
#endif
    }

    // Fallback aggregate disk rate if no per-device data available
    if (m.disks.isEmpty() || m.diskKBps <= 0.0)
    {
#if defined(Q_OS_MAC)
        vm_statistics64_data_t vm{};
        if (readVmStats(vm))
        {
            const QString key = QStringLiteral("_vmstats");
            const QPair<quint64, quint64> prev =
                prevDiskIO_.value(key, QPair<quint64, quint64>(vm.pageins, vm.pageouts));
            const qint64 dIn = static_cast<qint64>(vm.pageins) - static_cast<qint64>(prev.first);
            const qint64 dOut = static_cast<qint64>(vm.pageouts) - static_cast<qint64>(prev.second);
            static const double pageSizeKB = static_cast<double>(vm_page_size) / 1024.0;
            double diskKBps = (dIn + dOut) * pageSizeKB / intervalSecs;
            if (diskKBps < 0.0)
            {
                diskKBps = 0.0;
            }
            m.diskKBps = diskKBps;
            prevDiskIO_[key] = QPair<quint64, quint64>(vm.pageins, vm.pageouts);
        }
        else
        {
            m.diskKBps = 0.0;
        }
#elif defined(Q_OS_LINUX)
        Q_UNUSED(intervalSecs);
        m.diskKBps = 0.0; // TODO: hook into /proc/diskstats
#else
        Q_UNUSED(intervalSecs);
        m.diskKBps = 0.0;
#endif
    }

    lastTick_.restart();

    return m;
}

#if defined(Q_OS_MAC)
bool PlatformAdapter::readCpuPerCore(QVector<double> &out)
{
    natural_t cpuCount = 0;
    processor_info_array_t infoArray = nullptr;
    mach_msg_type_number_t infoCount = 0;
    kern_return_t kr = host_processor_info(mach_host_self(),
                                           PROCESSOR_CPU_LOAD_INFO,
                                           &cpuCount,
                                           &infoArray,
                                           &infoCount);
    if (kr != KERN_SUCCESS || cpuCount == 0 || !infoArray)
        return false;

    static QVector<quint64> prevUser, prevSys, prevIdle, prevNice;
    if (prevUser.size() != static_cast<int>(cpuCount))
    {
        prevUser = QVector<quint64>(cpuCount);
        prevSys = QVector<quint64>(cpuCount);
        prevIdle = QVector<quint64>(cpuCount);
        prevNice = QVector<quint64>(cpuCount);
    }

    out.resize(cpuCount);
    auto *loads = reinterpret_cast<processor_cpu_load_info_data_t *>(infoArray);
    for (natural_t i = 0; i < cpuCount; ++i)
    {
        const quint64 user = loads[i].cpu_ticks[CPU_STATE_USER];
        const quint64 sys = loads[i].cpu_ticks[CPU_STATE_SYSTEM];
        const quint64 idle = loads[i].cpu_ticks[CPU_STATE_IDLE];
        const quint64 nice = loads[i].cpu_ticks[CPU_STATE_NICE];

        const quint64 dUser = user - prevUser.at(i);
        const quint64 dSys = sys - prevSys.at(i);
        const quint64 dIdle = idle - prevIdle.at(i);
        const quint64 dNice = nice - prevNice.at(i);

        const quint64 used = dUser + dSys + dNice;
        const quint64 total = used + dIdle;
        const double pct = total ? static_cast<double>(used) / static_cast<double>(total) * 100.0 : 0.0;
        out[i] = qBound(0.0, pct, 100.0);

        prevUser[i] = user;
        prevSys[i] = sys;
        prevIdle[i] = idle;
        prevNice[i] = nice;
    }

    vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(infoArray), infoCount * sizeof(integer_t));
    return true;
}

bool PlatformAdapter::readSwap(quint64 &used, quint64 &total)
{
    used = total = 0;
    struct xsw_usage
    {
        uint64_t xsu_total;
        uint64_t xsu_avail;
        uint64_t xsu_used;
        uint64_t xsu_pagesize;
        int xsu_encrypted;
    } usage{};
    size_t len = sizeof(usage);
    if (sysctlbyname("vm.swapusage", &usage, &len, nullptr, 0) != 0)
        return false;
    total = usage.xsu_total;
    used = usage.xsu_used;
    return true;
}

bool PlatformAdapter::readDisks(QVector<DiskStat> &out)
{
    out.clear();
    int count = getfsstat(nullptr, 0, MNT_NOWAIT);
    if (count <= 0)
        return false;

    std::vector<struct statfs> stats(static_cast<size_t>(count));
    const int bufBytes = static_cast<int>(stats.size() * sizeof(struct statfs));
    count = getfsstat(stats.data(), bufBytes, MNT_NOWAIT);
    if (count <= 0)
        return false;

    for (int i = 0; i < count; ++i)
    {
        const auto &s = stats[static_cast<size_t>(i)];
        if ((s.f_flags & MNT_RDONLY) && s.f_blocks == 0)
            continue;

        DiskStat d;
        d.name = QString::fromUtf8(s.f_mntonname);
        const quint64 total = static_cast<quint64>(s.f_bsize) * static_cast<quint64>(s.f_blocks);
        const quint64 freeb = static_cast<quint64>(s.f_bsize) * static_cast<quint64>(s.f_bavail);
        d.total = total;
        d.used = total > freeb ? total - freeb : 0;
        d.rKBps = 0.0;
        d.wKBps = 0.0;
        out.push_back(std::move(d));
    }
    return !out.isEmpty();
}

bool PlatformAdapter::readNets(QVector<NetStat> &out)
{
    out.clear();
    ifaddrs *ifs = nullptr;
    if (getifaddrs(&ifs) != 0)
        return false;

    const double secs = std::max(0.001, lastIntervalSecs_);
    for (auto *it = ifs; it; it = it->ifa_next)
    {
        if (!it->ifa_name || !it->ifa_addr)
            continue;
        if (!(it->ifa_flags & IFF_UP) || (it->ifa_flags & IFF_LOOPBACK))
            continue;

        auto *data = reinterpret_cast<if_data *>(it->ifa_data);
        if (!data)
            continue;

        const QString name = QString::fromUtf8(it->ifa_name);
        const quint64 rx = data->ifi_ibytes;
        const quint64 tx = data->ifi_obytes;
        const auto prev = prevIfBytes_.value(name, QPair<quint64, quint64>(rx, tx));
        double rxKBps = static_cast<double>(rx - prev.first) / secs / 1024.0;
        double txKBps = static_cast<double>(tx - prev.second) / secs / 1024.0;
        if (rxKBps < 0.0)
            rxKBps = 0.0;
        if (txKBps < 0.0)
            txKBps = 0.0;

        prevIfBytes_[name] = QPair<quint64, quint64>(rx, tx);

        NetStat n;
        n.name = name;
        n.rxKBps = rxKBps;
        n.txKBps = txKBps;
        out.push_back(std::move(n));
    }
    freeifaddrs(ifs);
    return !out.isEmpty();
}
#elif defined(Q_OS_LINUX)
bool PlatformAdapter::readCpuPerCore(QVector<double> &out)
{
    Q_UNUSED(out);
    return false;
}

bool PlatformAdapter::readSwap(quint64 &used, quint64 &total)
{
    Q_UNUSED(used);
    Q_UNUSED(total);
    return false;
}

bool PlatformAdapter::readDisks(QVector<DiskStat> &out)
{
    Q_UNUSED(out);
    return false;
}

bool PlatformAdapter::readNets(QVector<NetStat> &out)
{
    Q_UNUSED(out);
    return false;
}
#endif

// ====================== listProcesses ======================
QVector<ProcessInfo> PlatformAdapter::listProcesses() const
{
    QVector<ProcessInfo> out;
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    QProcess ps;
    ps.start("/bin/ps", {"-axo", "pid,pcpu,rss,state,comm"});
    if (!ps.waitForFinished(1500))
        return out;
    QTextStream ts(ps.readAllStandardOutput());
    QString header = ts.readLine(); // skip
    while (!ts.atEnd())
    {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty())
            continue;
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 6)
            continue;
        bool okPid = false, okCpu = false, okRss = false;
        qint64 pid = parts[0].toLongLong(&okPid);
        double cpu = parts[1].toDouble(&okCpu);
        quint64 rssKB = parts[2].toULongLong(&okRss);
        QString state = parts[3];
        QString tty = parts[4];
          QString cmd   = parts.mid(5).join(" ");

        if (!okPid || !okCpu || !okRss) continue;

        // Normalize display name: basename of first token/path
        QString exe = cmd;
        int space = exe.indexOf(' ');
        if (space > 0) exe = exe.left(space);
        int slash = exe.lastIndexOf('/');
        QString name = (slash >= 0) ? exe.mid(slash+1) : exe;
        // if (okPid && okCpu && okRss)
        // {
        //     out.push_back(ProcessInfo{pid, name, cpu, rssKB * 1024ULL, state});
        // }

         bool hasTTY = !(tty == "?" || tty == "??" || tty == "-");
        bool inAppsPath = exe.contains(".app/") ||
                          exe.startsWith("/Applications/") ||
                          exe.startsWith(QDir::homePath() + "/Applications/");
        bool isApp = hasTTY || inAppsPath;

        out.push_back(ProcessInfo{
            pid, name, cpu, rssKB*1024ULL, state, /*diskKBps*/0.0, /*netKBps*/0.0, isApp
        });
    
    }
#elif defined(Q_OS_WIN)
    QProcess p;
    p.start("powershell", {"-NoProfile", "-Command",
                           "Get-Process | Select-Object Id,ProcessName,WS | Format-Table -HideTableHeaders"});
    if (!p.waitForFinished(3000))
        return out;
    QTextStream ts(p.readAllStandardOutput());
    while (!ts.atEnd())
    {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty())
            continue;
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 3)
            continue;
        bool okPid = false, okWs = false;
        qint64 pid = parts[0].toLongLong(&okPid);
        quint64 ws = parts.last().toULongLong(&okWs);
        QString name = parts.mid(1, parts.size() - 2).join(" ");
        if (okPid && okWs)
        {
            out.push_back(ProcessInfo{pid, name, 0.0, ws, QString()});
        }
    }
#endif
    return out;
}

// ====================== termination / existence ======================
bool PlatformAdapter::terminateProcess(qint64 pid, bool force)
{
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    int sig = force ? SIGKILL : SIGTERM;
    return (::kill((pid_t)pid, sig) == 0);
#elif defined(Q_OS_WIN)
    QProcess p;
    if (force)
        p.start("taskkill", {"/PID", QString::number(pid), "/T", "/F"});
    else
        p.start("taskkill", {"/PID", QString::number(pid)});
    p.waitForFinished(3000);
    return (p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0);
#else
    Q_UNUSED(pid);
    Q_UNUSED(force);
    return false;
#endif
}

bool PlatformAdapter::processExists(qint64 pid) const
{
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    if (::kill((pid_t)pid, 0) == 0)
        return true;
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
