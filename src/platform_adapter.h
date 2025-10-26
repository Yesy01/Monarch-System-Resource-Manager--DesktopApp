#pragma once
#include <QtCore/QDateTime>
#include <QtCore/QVector>
#include <QtCore/QString>
#include <QtCore/QHash>
#include <QtCore/QElapsedTimer>
#include <QtCore/QPair>
#include <utility>

// Forward declarations for macOS-only types (implementation .cpp must include
// the proper system headers when compiled on macOS).
#if defined(Q_OS_MAC)
struct vm_statistics64;
#endif

// ---------- Per-component stats ----------
struct DiskStat {
    QString  name;          // device or mount display name
    double   rKBps{0.0};    // read KB/s
    double   wKBps{0.0};    // write KB/s
    quint64  used{0};       // bytes used
    quint64  total{0};      // total bytes
};

struct NetStat {
    QString name;    // interface name (e.g., en0, eth0)
    double  rxKBps{0.0};
    double  txKBps{0.0};
    quint64 rxBytes{0};
    quint64 txBytes{0};
};

// ---------- Aggregated system snapshot ----------
struct SystemMetrics {
    QDateTime timestamp;

    // CPU
    double            cpuPercent{0.0};     // aggregate
    QVector<double>   cpuPerCore;          // per-core % (optional)

    // Memory
    quint64 memUsed{0};
    quint64 memTotal{0};
    quint64 memSwapUsed{0};
    quint64 memSwapTotal{0};

    // Disk
    double            diskKBps{0.0};       // aggregate r+w KB/s
    QVector<DiskStat> disks;               // per-device/mount stats (optional)

    // Net
    double            netKBps{0.0};        // aggregate rx+tx KB/s
    QVector<NetStat>  nets;                // per-interface stats (optional)
};

// ---------- Per-process snapshot ----------
struct ProcessInfo {
    qint64  pid{0};
    QString name;
    double  cpuPercent{0.0};
    quint64 memBytes{0};
    QString state;              // e.g. "R", "S"
    double  diskReadKBps{0.0};
    double  diskWriteKBps{0.0};
    double  diskKBps{0.0};      // aggregate (read + write)
    double  netKBps{0.0};       // placeholder; optional
    bool    isApp{false};       // heuristic classification

    ProcessInfo() = default;
    ProcessInfo(qint64 p, QString n, double cpu, quint64 mem,
                QString st, double read = 0.0, double write = 0.0,
                double agg = 0.0, double net = 0.0, bool app = false)
        : pid(p),
          name(std::move(n)),
          cpuPercent(cpu),
          memBytes(mem),
          state(std::move(st)),
          diskReadKBps(read),
          diskWriteKBps(write),
          diskKBps(agg),
          netKBps(net),
          isApp(app)
    {}
};

// ---------- CPU tick storage for deltas ----------
struct CpuTicks {
    quint64 user{0}, sys{0}, idle{0}, nice{0};
#if defined(Q_OS_LINUX)
    quint64 iowait{0}, irq{0}, softirq{0}, steal{0};
#endif
};

class PlatformAdapter {
public:
    PlatformAdapter();
    ~PlatformAdapter() = default;

    // Poll a fresh SystemMetrics snapshot (collects CPU/mem/disk/net + optional details).
    // This is the main entry point used by the collector.
    SystemMetrics pollMetrics();

    // Process enumeration and control
    QVector<ProcessInfo> listProcesses() const;
    bool                 terminateProcess(qint64 pid, bool force = false);
    bool                 processExists(qint64 pid) const;
    QString              lastError() const { return lastError_; }

private:
    // ---------------- CPU helpers ----------------
    bool readCpuTicks(CpuTicks& out) const;
    bool readCpuPerCore(QVector<double>& out) const;
    bool readSwap(quint64& used, quint64& total) const;
    bool readDisks(QVector<DiskStat>& out) const;
    bool readNets(QVector<NetStat>& out) const;

    // ---------------- Memory helpers ----------------
    bool readMemTotals(quint64& used, quint64& total) const;
    bool readSwapTotals(quint64& used, quint64& total) const;

    // ---------------- Rate computation utilities ----------------
    // Previous aggregate CPU ticks
    bool     havePrev_{false};
    CpuTicks prev_{};

    // Previous per-core ticks (optional)
    bool                 havePrevCores_{false};
    QVector<CpuTicks>    prevCores_; // size = num cores

    // Timekeeping (wall clock) used to compute KB/s rates
    QElapsedTimer        lastTick_;
    double               lastIntervalSecs_{1.0};

    // Per-interface previous counters: name -> (rxBytes, txBytes)
    mutable QHash<QString, QPair<quint64, quint64>> prevIfBytes_;

    // Per-device previous IO counters: name -> (rBytes, wBytes)
    QHash<QString, QPair<quint64, quint64>> prevDiskIO_;

    // Simple helpers to compute KB/s given previous counters
    static double computeKbPerSec(quint64 prevBytes, quint64 curBytes, double intervalSecs) {
        if (intervalSecs <= 0.0) return 0.0;
        if (curBytes < prevBytes) { // counter wrapped or reset
            return 0.0;
        }
        return (double)(curBytes - prevBytes) / 1024.0 / intervalSecs;
    }

// #if defined(Q_OS_MAC)
//     // Optional helpers / forward declarations for macOS implementation
//     static bool readVmStats(struct vm_statistics64& out) const; // implemented in .cpp (includes mach headers)
// #endif

    // Non-copyable (QObjects/Qt types often non-copyable in practice)
    PlatformAdapter(const PlatformAdapter&) = delete;
    PlatformAdapter& operator=(const PlatformAdapter&) = delete;

    mutable QString lastError_;
};
