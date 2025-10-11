#include "platform_adapter.h"
#ifdef Q_OS_LINUX
#include <QFile>
#include <QTextStream>

bool PlatformAdapter::read(SystemMetrics& out) {
    // TODO: parse /proc/stat -> cpuPercent (delta-based)
    // TODO: parse /proc/meminfo -> memUsed/memTotal
    // TODO: parse /proc/diskstats -> rKBps/wKBps per device (delta sectors*512 / interval / 1024)
    // TODO: parse /proc/net/dev -> rx/tx KB/s per iface (delta bytes / interval / 1024)

    out.cpuPercent = 0.0;
    out.memUsed = 0; out.memTotal = 0;
    out.nets.clear(); out.disks.clear();
    return true; // returns something so UI runs
}
#endif
