// src/platform_adapter.cpp
#include "platform_adapter.h"

#include <QProcess>
#include <QTextStream>
#include <QRegularExpression>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QByteArray>
#include <algorithm>
#include <vector>
#include <utility>
#include <errno.h>
#include <cstring>
#if defined(Q_OS_UNIX)
#  include <signal.h>
#endif
#if defined(Q_OS_WIN)
#  include <windows.h>
#  include <QString>
static QString formatWinErr(DWORD e)
{
    LPWSTR buf = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                        FORMAT_MESSAGE_IGNORE_INSERTS;
    DWORD len = FormatMessageW(flags, nullptr, e, 0, reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    QString out;
    if (len && buf)
        out = QString::fromWCharArray(buf).trimmed();
    if (buf)
        LocalFree(buf);
    if (out.isEmpty())
        out = QStringLiteral("Unknown error (%1)").arg(static_cast<unsigned long>(e));
    return out;
}
#endif

#if defined(Q_OS_MAC)
  #include <sys/sysctl.h>
  #include <sys/mount.h>     // getfsstat, struct statfs
  #include <ifaddrs.h>
  #include <net/if.h>
  #include <net/if_var.h>
  #include <net/if_types.h>
  #include <net/route.h>
  #include <mach/mach.h>
  #include <mach/mach_host.h>
  #include <libproc.h>
  bool readVmStats(vm_statistics64& out) 
{
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    kern_return_t kr = host_statistics64(mach_host_self(),
                                         HOST_VM_INFO64,
                                         reinterpret_cast<host_info64_t>(&out),
                                         &count);
    return (kr == KERN_SUCCESS) && (count == HOST_VM_INFO64_COUNT);
}
#elif defined(Q_OS_LINUX)
  #include <unistd.h>
  #include <ifaddrs.h>
  #include <net/if.h>
  #include <fstream>
  #include <set>
  #include <sstream>
  #include <sys/statvfs.h>
#endif

// ---------------- Constructor ----------------
PlatformAdapter::PlatformAdapter()
{
    lastTick_.start();
    lastIntervalSecs_ = 1.0;
    havePrev_ = false;
    havePrevCores_ = false;
}

// ---------------- CPU ticks (platform) ----------------
#if defined(Q_OS_MAC)
bool PlatformAdapter::readCpuTicks(CpuTicks& out) const
{
    host_cpu_load_info_data_t info{};
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO,
                        reinterpret_cast<host_info_t>(&info), &count) != KERN_SUCCESS)
        return false;
    out.user = info.cpu_ticks[CPU_STATE_USER];
    out.sys  = info.cpu_ticks[CPU_STATE_SYSTEM];
    out.idle = info.cpu_ticks[CPU_STATE_IDLE];
    out.nice = info.cpu_ticks[CPU_STATE_NICE];
    return true;
}
#elif defined(Q_OS_LINUX)
/** Parse /proc/stat first "cpu" line into CpuTicks (user, nice, sys, idle, iowait, irq, softirq, steal) */
static bool parseProcStatLine(CpuTicks &t)
{
    std::ifstream f("/proc/stat");
    if (!f.is_open()) return false;
    std::string cpu;
    // read first line
    if (!(f >> cpu)) return false;
    if (cpu != "cpu") return false;
    // fields: user nice system idle iowait irq softirq steal ...
    f >> t.user >> t.nice >> t.sys >> t.idle >> t.iowait >> t.irq >> t.softirq >> t.steal;
    return true;
}
bool PlatformAdapter::readCpuTicks(CpuTicks& out) const
{
    return parseProcStatLine(out);
}
#else
bool PlatformAdapter::readCpuTicks(CpuTicks& out) const
{
    Q_UNUSED(out);
    return false;
}
#endif

// ---------------- per-core CPU percentages ----------------
// Signature matches header: bool readCpuPerCore(QVector<double>& out);
#if defined(Q_OS_MAC)
bool PlatformAdapter::readCpuPerCore(QVector<double>& out) const
{
    natural_t cpuCount = 0;
    processor_info_array_t infoArray = nullptr;
    mach_msg_type_number_t infoCount = 0;
    kern_return_t kr = host_processor_info(mach_host_self(),
                                           PROCESSOR_CPU_LOAD_INFO,
                                           &cpuCount,
                                           &infoArray,
                                           &infoCount);
    if (kr != KERN_SUCCESS || cpuCount == 0 || !infoArray) return false;

    // static previous arrays to compute deltas across calls
    static QVector<quint64> prevUser, prevSys, prevIdle, prevNice;
    if ((int)cpuCount != prevUser.size()) {
        prevUser.fill(0, (int)cpuCount);
        prevSys.fill(0, (int)cpuCount);
        prevIdle.fill(0, (int)cpuCount);
        prevNice.fill(0, (int)cpuCount);
    }

    out.resize((int)cpuCount);
    auto *loads = reinterpret_cast<processor_cpu_load_info_data_t *>(infoArray);

    for (natural_t i = 0; i < cpuCount; ++i) {
        const quint64 user = loads[i].cpu_ticks[CPU_STATE_USER];
        const quint64 sys  = loads[i].cpu_ticks[CPU_STATE_SYSTEM];
        const quint64 idle = loads[i].cpu_ticks[CPU_STATE_IDLE];
        const quint64 nice = loads[i].cpu_ticks[CPU_STATE_NICE];

        const quint64 dUser = user - prevUser.at((int)i);
        const quint64 dSys  = sys  - prevSys.at((int)i);
        const quint64 dIdle = idle - prevIdle.at((int)i);
        const quint64 dNice = nice - prevNice.at((int)i);

        const quint64 used = dUser + dSys + dNice;
        const quint64 total = used + dIdle;
        const double pct = total ? (double)used / (double)total * 100.0 : 0.0;
        out[(int)i] = qBound(0.0, pct, 100.0);

        prevUser[(int)i] = user;
        prevSys[(int)i]  = sys;
        prevIdle[(int)i] = idle;
        prevNice[(int)i] = nice;
    }

    vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(infoArray), infoCount * sizeof(integer_t));
    return true;
}
#elif defined(Q_OS_LINUX)
bool PlatformAdapter::readCpuPerCore(QVector<double>& out) const
{
    // Read all "cpuN" lines from /proc/stat
    std::ifstream f("/proc/stat");
    if (!f.is_open()) return false;

    std::string line;
    QVector<std::array<quint64,8>> coresNow;
    while (std::getline(f, line)) {
        if (line.rfind("cpu", 0) != 0) break; // lines start with "cpu"
        if (line.size() > 3 && isdigit(line[3])) {
            // cpuN line
            std::istringstream ss(line);
            std::string cpuLabel;
            ss >> cpuLabel;
            std::array<quint64,8> vals = {0,0,0,0,0,0,0,0};
            for (int i=0;i<8;i++) ss >> vals[i];
            coresNow.push_back(vals);
        }
    }
    if (coresNow.empty()) return false;

    static QVector<std::array<quint64,8>> prev;
    if (prev.size() != (int)coresNow.size()) {
        prev = coresNow; // first sample, initialize and return zeros
        out.resize((int)coresNow.size());
        std::fill(out.begin(), out.end(), 0.0);
        return true;
    }

    out.resize((int)coresNow.size());
    for (int i=0;i<(int)coresNow.size();++i) {
        const auto &a = prev.at(i);
        const auto &b = coresNow.at(i);
        quint64 used = (b[0]-a[0]) + (b[1]-a[1]) + (b[2]-a[2]) + (b[5]-a[5]) + (b[6]-a[6]) + (b[7]-a[7]); // user nice sys irq softirq steal
        quint64 idle = (b[3]-a[3]) + (b[4]-a[4]); // idle + iowait
        quint64 total = used + idle;
        out[i] = total ? (double)used / (double)total * 100.0 : 0.0;
    }
    prev = coresNow;
    return true;
}
#else
bool PlatformAdapter::readCpuPerCore(QVector<double>&) const { return false; }
#endif

// ---------------- Swap totals ----------------
#if defined(Q_OS_MAC)
bool PlatformAdapter::readSwap(quint64& used, quint64& total) const
{
    used = total = 0;
    struct xsw_usage su;
    size_t len = sizeof(su);
    if (sysctlbyname("vm.swapusage", &su, &len, nullptr, 0) != 0) return false;
    total = (quint64)su.xsu_total;
    used  = (quint64)su.xsu_used;
    return true;
}
#elif defined(Q_OS_LINUX)
bool PlatformAdapter::readSwap(quint64& used, quint64& total) const
{
    used = total = 0;
    std::ifstream f("/proc/meminfo");
    if (!f.is_open()) return false;
    std::string key;
    quint64 val;
    std::string unit;
    quint64 swapTotalKB = 0, swapFreeKB = 0;
    while (f >> key >> val >> unit) {
        if (key == "SwapTotal:") swapTotalKB = val;
        else if (key == "SwapFree:") swapFreeKB = val;
    }
    total = swapTotalKB * 1024ULL;
    used  = (swapTotalKB > 0) ? (swapTotalKB - swapFreeKB) * 1024ULL : 0;
    return true;
}
#else
bool PlatformAdapter::readSwap(quint64&, quint64&) const { return false; }
#endif

// ---------------- Disks / mounts ----------------
#if defined(Q_OS_MAC)
bool PlatformAdapter::readDisks(QVector<DiskStat>& out) const
{
    out.clear();
    int n = getfsstat(nullptr, 0, MNT_NOWAIT);
    if (n <= 0) return false;
    std::vector<struct statfs> buf((size_t)n);
    n = getfsstat(buf.data(), (int)(buf.size()*sizeof(struct statfs)), MNT_NOWAIT);
    if (n <= 0) return false;
    for (int i=0;i<n;++i) {
        const auto &s = buf[(size_t)i];
        DiskStat d;
        d.name = QString::fromUtf8(s.f_mntonname);
        const quint64 total = (quint64)s.f_blocks * (quint64)s.f_bsize;
        const quint64 freeb = (quint64)s.f_bavail * (quint64)s.f_bsize;
        d.total = total;
        d.used = total > freeb ? total - freeb : 0;
        d.rKBps = 0.0;
        d.wKBps = 0.0;
        out.push_back(std::move(d));
    }
    return !out.isEmpty();
}
#elif defined(Q_OS_LINUX)
bool PlatformAdapter::readDisks(QVector<DiskStat>& out) const
{
    out.clear();
    // Use /proc/mounts to iterate mount points then statvfs
    std::ifstream mounts("/proc/mounts");
    if (!mounts.is_open()) return false;
    std::string line;
    std::set<std::string> seen;
    while (std::getline(mounts, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string dev, mnt, type;
        ss >> dev >> mnt >> type;
        if (seen.count(mnt)) continue;
        seen.insert(mnt);
        struct statvfs st;
        if (statvfs(mnt.c_str(), &st) == 0) {
            DiskStat d;
            d.name = QString::fromStdString(mnt);
            quint64 total = (quint64)st.f_blocks * (quint64)st.f_frsize;
            quint64 freeb = (quint64)st.f_bavail * (quint64)st.f_frsize;
            d.total = total;
            d.used = total > freeb ? total - freeb : 0;
            d.rKBps = d.wKBps = 0.0;
            out.push_back(std::move(d));
        }
    }
    return !out.isEmpty();
}
#else
bool PlatformAdapter::readDisks(QVector<DiskStat>&) const { return false; }
#endif

// ---------------- Network interfaces ----------------
#if defined(Q_OS_MAC)
bool PlatformAdapter::readNets(QVector<NetStat>& out) const
{
    out.clear();

    int mib[6] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_IFLIST2, 0};
    size_t len = 0;
    if (sysctl(mib, 6, nullptr, &len, nullptr, 0) < 0 || len == 0)
        return false;

    QByteArray buf;
    buf.resize(static_cast<int>(len));
    if (sysctl(mib, 6, buf.data(), &len, nullptr, 0) < 0)
        return false;

    char *ptr = buf.data();
    char *end = ptr + len;
    while (ptr < end) {
        auto *ifm = reinterpret_cast<if_msghdr2 *>(ptr);
        if (ifm->ifm_type == RTM_IFINFO2) {
            char name[IFNAMSIZ] = {0};
            if_indextoname(ifm->ifm_index, name);
            if (name[0] != '\0') {
                const bool up = (ifm->ifm_flags & IFF_UP);
                const bool loopback = (ifm->ifm_flags & IFF_LOOPBACK);
                if (up && !loopback) {
                    NetStat s;
                    s.name    = QString::fromLatin1(name);
                    s.rxBytes = ifm->ifm_data.ifi_ibytes;
                    s.txBytes = ifm->ifm_data.ifi_obytes;
                    out.push_back(s);
                }
            }
        }
        if (ifm->ifm_msglen == 0)
            break;
        ptr += ifm->ifm_msglen;
    }
    return !out.isEmpty();
}
#elif defined(Q_OS_LINUX)
bool PlatformAdapter::readNets(QVector<NetStat>& out) const
{
    out.clear();
    QFile dev(QStringLiteral("/proc/net/dev"));
    if (!dev.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    // skip headers
    dev.readLine();
    dev.readLine();

    while (!dev.atEnd()) {
        const QString rawLine = QString::fromUtf8(dev.readLine());
        const QStringList parts = rawLine.split(':');
        if (parts.size() != 2)
            continue;

        const QString iface = parts[0].trimmed();
        if (iface.isEmpty())
            continue;

        const QStringList fields = parts[1].simplified().split(' ', Qt::SkipEmptyParts);
        if (fields.size() < 16)
            continue;

        NetStat s;
        s.name    = iface;
        s.rxBytes = fields[0].toULongLong();
        s.txBytes = fields[8].toULongLong();
        out.push_back(s);
    }

    return !out.isEmpty();
}
#else
bool PlatformAdapter::readNets(QVector<NetStat>&) const { return false; }
#endif

// ---------------- pollMetrics (main) ----------------
SystemMetrics PlatformAdapter::pollMetrics()
{
    SystemMetrics m;
    m.timestamp = QDateTime::currentDateTimeUtc();

    // compute interval from lastTick_
    double intervalSecs = 1.0;
    if (lastTick_.isValid()) {
        intervalSecs = std::max<qint64>(1, lastTick_.elapsed()) / 1000.0;
    }
    lastIntervalSecs_ = intervalSecs;

    // CPU aggregate
    CpuTicks cur{};
    if (readCpuTicks(cur)) {
        double cpuPct = 0.0;
        if (havePrev_) {
            // cross-platform compute: used = (user+sys+nice) delta
            quint64 used = (cur.user - prev_.user) + (cur.sys - prev_.sys) + (cur.nice - prev_.nice);
#if defined(Q_OS_LINUX)
            // include iowait as idle component on linux
            quint64 idle = (cur.idle - prev_.idle) + (cur.iowait - prev_.iowait);
#else
            quint64 idle = (cur.idle - prev_.idle);
#endif
            quint64 total = used + idle;
            if (total > 0) cpuPct = (double)used / (double)total * 100.0;
        }
        prev_ = cur;
        havePrev_ = true;
        m.cpuPercent = qBound(0.0, cpuPct, 100.0);
    }

    // per-core CPU
    QVector<double> perCore;
    if (readCpuPerCore(perCore)) {
        m.cpuPerCore = std::move(perCore);
    }

    // Memory totals
#if defined(Q_OS_MAC)
    uint64_t memsize = 0; size_t len = sizeof(memsize);
    sysctlbyname("hw.memsize", &memsize, &len, nullptr, 0);
    m.memTotal = memsize;
    vm_statistics64 vm;
    if (readVmStats(vm))  {
        uint64_t pageSize = 0; len = sizeof(pageSize);
        sysctlbyname("hw.pagesize", &pageSize, &len, nullptr, 0);
        const uint64_t active = vm.active_count + vm.inactive_count + vm.wire_count;
        uint64_t usedBytes = active * pageSize;
        if (usedBytes > memsize) usedBytes = memsize;
        m.memUsed = usedBytes;
    }
    // swap
    quint64 swapUsed = 0, swapTotal = 0;
    if (readSwap(swapUsed, swapTotal)) {
        m.memSwapUsed = swapUsed;
        m.memSwapTotal = swapTotal;
    }
#elif defined(Q_OS_LINUX)
    // read /proc/meminfo
    std::ifstream mf("/proc/meminfo");
    quint64 memTotalKB = 0, memAvailKB = 0;
    if (mf.is_open()) {
        std::string key;
        quint64 val;
        std::string unit;
        while (mf >> key >> val >> unit) {
            if (key == "MemTotal:") memTotalKB = val;
            else if (key == "MemAvailable:") memAvailKB = val;
        }
    }
    m.memTotal = memTotalKB * 1024ULL;
    m.memUsed = (memAvailKB > 0 && memTotalKB > 0) ? (m.memTotal - memAvailKB * 1024ULL) : 0;
    quint64 swapU=0, swapT=0;
    if (readSwap(swapU, swapT)) {
        m.memSwapUsed = swapU;
        m.memSwapTotal = swapT;
    }
#else
    m.memTotal = 0;
    m.memUsed = 0;
#endif

    // per-interface nets
    QVector<NetStat> rawInterfaces;
    if (readNets(rawInterfaces)) {
        m.nets.clear();
        m.nets.reserve(rawInterfaces.size());

        double totalNet = 0.0;
        for (const auto &ifaceStat : rawInterfaces) {
            const QString key = QStringLiteral("if:%1").arg(ifaceStat.name);
            const auto prev = prevIfBytes_.value(key, QPair<quint64,quint64>(ifaceStat.rxBytes, ifaceStat.txBytes));
            const qint64 dRx = static_cast<qint64>(ifaceStat.rxBytes) - static_cast<qint64>(prev.first);
            const qint64 dTx = static_cast<qint64>(ifaceStat.txBytes) - static_cast<qint64>(prev.second);

            NetStat stat = ifaceStat;
            stat.rxKBps = dRx > 0 ? double(dRx) / intervalSecs / 1024.0 : 0.0;
            stat.txKBps = dTx > 0 ? double(dTx) / intervalSecs / 1024.0 : 0.0;

            m.nets.push_back(stat);
            totalNet += stat.rxKBps + stat.txKBps;

            prevIfBytes_[key] = QPair<quint64,quint64>(ifaceStat.rxBytes, ifaceStat.txBytes);
        }

        m.netKBps = totalNet;
    } else {
        // fallback: aggregate all interfaces via prevIfBytes_ "_total" key
#if defined(Q_OS_MAC)
        quint64 aggRx=0, aggTx=0;
        ifaddrs *ifs = nullptr;
        if (getifaddrs(&ifs) == 0) {
            for (auto *it = ifs; it; it = it->ifa_next) {
                if (!it->ifa_addr) continue;
                if (!(it->ifa_flags & IFF_UP)) continue;
                if (it->ifa_flags & IFF_LOOPBACK) continue;
                if (auto *data = reinterpret_cast<if_data*>(it->ifa_data)) {
                    aggRx += data->ifi_ibytes;
                    aggTx += data->ifi_obytes;
                }
            }
            freeifaddrs(ifs);
        }
        const auto prev = prevIfBytes_.value(QStringLiteral("_total"), QPair<quint64,quint64>(aggRx, aggTx));
        const qint64 dRx = static_cast<qint64>(aggRx) - static_cast<qint64>(prev.first);
        const qint64 dTx = static_cast<qint64>(aggTx) - static_cast<qint64>(prev.second);
        double netKBps = (dRx + dTx) > 0 ? (double)(dRx + dTx) / intervalSecs / 1024.0 : 0.0;
        if (netKBps < 0.0) netKBps = 0.0;
        m.netKBps = netKBps;
        prevIfBytes_[QStringLiteral("_total")] = QPair<quint64,quint64>(aggRx, aggTx);
#else
        // Linux fallback not implemented yet
        m.netKBps = 0.0;
#endif
    }

    // disks (per mount) and diskKBps via vm stats on macOS
    QVector<DiskStat> disks;
    if (readDisks(disks)) {
        m.disks = std::move(disks);
        double totalDiskKB = 0.0;
        for (const auto &d : m.disks)
            totalDiskKB += (d.rKBps + d.wKBps);
        m.diskKBps = totalDiskKB;
    } else {
#if defined(Q_OS_MAC)
        // fallback: vm pageins/pageouts
        vm_statistics64 vm2;
        if (readVmStats(vm2)) {
            const QString key = QStringLiteral("_vmstats");
            const QPair<quint64,quint64> prev = prevDiskIO_.value(key, QPair<quint64,quint64>(vm2.pageins, vm2.pageouts));
            const qint64 dIn = static_cast<qint64>(vm2.pageins) - static_cast<qint64>(prev.first);
            const qint64 dOut = static_cast<qint64>(vm2.pageouts) - static_cast<qint64>(prev.second);
            // page size:
            uint64_t pageSize = 0; size_t len = sizeof(pageSize);
            sysctlbyname("hw.pagesize", &pageSize, &len, nullptr, 0);
            const double pageKB = pageSize > 0 ? (double)pageSize / 1024.0 : 4.0;
            double diskKBps = ((dIn + dOut) > 0) ? (double)(dIn + dOut) * pageKB / intervalSecs : 0.0;
            if (diskKBps < 0.0) diskKBps = 0.0;
            m.diskKBps = diskKBps;
            prevDiskIO_[key] = QPair<quint64,quint64>(vm2.pageins, vm2.pageouts);
        } else {
            m.diskKBps = 0.0;
        }
#else
        m.diskKBps = 0.0;
#endif
    }

    // update lastTick_
    lastTick_.restart();
    return m;
}

// ---------------- listProcesses ----------------
QVector<ProcessInfo> PlatformAdapter::listProcesses() const
{
    QVector<ProcessInfo> out;
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    QProcess ps;
    // Include tty column to help classify GUI apps on macOS
    ps.start("/bin/ps", {"-axo", "pid,pcpu,rss,state,tty,comm"});
    if (!ps.waitForFinished(1500)) return out;
    QTextStream ts(ps.readAllStandardOutput());
    ts.readLine(); // skip header
    while (!ts.atEnd()) {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty()) continue;
        const QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 6) continue;
        bool okPid=false, okCpu=false, okRss=false;
        qint64 pid = parts[0].toLongLong(&okPid);
        double cpu = parts[1].toDouble(&okCpu);
        quint64 rssKB = parts[2].toULongLong(&okRss);
        QString state = parts[3];
        QString tty = parts[4];
        QString cmd = parts.mid(5).join(" ");
        if (!okPid || !okCpu || !okRss) continue;
        // normalize name
        QString exe = cmd;
        int space = exe.indexOf(' ');
        if (space > 0) exe = exe.left(space);
        int slash = exe.lastIndexOf('/');
        QString name = (slash >= 0) ? exe.mid(slash+1) : exe;
        bool hasTTY = !(tty == "?" || tty == "??" || tty == "-");
        bool inAppsPath = exe.contains(".app/") ||
                          exe.startsWith("/Applications/") ||
                          exe.startsWith(QDir::homePath() + "/Applications/");
        bool isApp = hasTTY || inAppsPath;
        out.push_back(ProcessInfo{pid, name, cpu, rssKB*1024ULL, state,
                                  0.0, 0.0, 0.0, 0.0, isApp});
    }
#elif defined(Q_OS_WIN)
    QProcess p;
    p.start("powershell", {"-NoProfile", "-Command", "Get-Process | Select-Object Id,ProcessName,WS | Format-Table -HideTableHeaders"});
    if (!p.waitForFinished(3000)) return out;
    QTextStream ts(p.readAllStandardOutput());
    while (!ts.atEnd()) {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty()) continue;
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 3) continue;
        bool okPid=false, okWs=false;
        qint64 pid = parts[0].toLongLong(&okPid);
        quint64 ws = parts.last().toULongLong(&okWs);
        QString name = parts.mid(1, parts.size()-2).join(" ");
        if (okPid && okWs) out.push_back(ProcessInfo{pid, name, 0.0, ws, QString(),
                                                     0.0, 0.0, 0.0, 0.0, false});
    }
#endif
    return out;
}

// ---------------- terminate / exists ----------------
bool PlatformAdapter::terminateProcess(qint64 pid, bool force)
{
    lastError_.clear();
#if defined(Q_OS_UNIX)
    const int sig = force ? SIGKILL : SIGTERM;
    if (::kill(static_cast<pid_t>(pid), sig) == 0)
        return true;
    lastError_ = QString::fromLocal8Bit(strerror(errno));
    return false;
#elif defined(Q_OS_WIN)
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    if (!h) {
        lastError_ = formatWinErr(GetLastError());
        return false;
    }
    BOOL ok = TerminateProcess(h, 1);
    if (!ok)
        lastError_ = formatWinErr(GetLastError());
    CloseHandle(h);
    Q_UNUSED(force);
    return ok;
#else
    Q_UNUSED(pid);
    Q_UNUSED(force);
    lastError_ = QStringLiteral("Terminate not supported on this platform");
    return false;
#endif
}

bool PlatformAdapter::processExists(qint64 pid) const
{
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
    Q_UNUSED(pid); return false;
#endif
}
