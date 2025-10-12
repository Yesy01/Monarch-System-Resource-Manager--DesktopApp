#pragma once

#include <QtCore>
#include <QVector>
#include <QString>
#include <QHash>
#include <QPair>

// ---------- Per-component stats ----------
struct DiskStat {
    QString name;           // device or mount display name
    double  rKBps{};        // read rate
    double  wKBps{};        // write rate
    quint64 used{};         // bytes
    quint64 total{};        // bytes
};

struct NetStat {
    QString name;           // interface (e.g. en0, eth0)
    double  rxKBps{};       // receive rate
    double  txKBps{};       // transmit rate
};

// ---------- Aggregated system snapshot ----------
struct SystemMetrics {
    QDateTime timestamp;

    // Existing aggregate fields (already in use by your UI)
    double  cpuPercent{};   // keep
    quint64 memUsed{};      // bytes
    quint64 memTotal{};     // bytes
    double  diskKBps{};     // total r+w (keep)
    double  netKBps{};      // total rx+tx (keep)

    // NEW: richer details (optional for UI to consume)
    QVector<double> cpuPerCore;  // % per core (0..100)
    quint64 swapUsed{};          // bytes
    quint64 swapTotal{};         // bytes
    QVector<DiskStat> disks;     // per device / mount
    QVector<NetStat>  nets;      // per interface
};

// ---------- CPU tick storage for deltas ----------
struct CpuTicks {
    quint64 user{}, sys{}, idle{}, nice{};
#if defined(Q_OS_LINUX)
    quint64 iowait{}, irq{}, softirq{}, steal{};
#endif
};

struct ProcessInfo {
    qint64  pid{};
    QString name;        
    double  cpuPercent{};
    quint64 memBytes{};
    QString state;       
    double  diskKBps{};  // placeholder (0 for now)
    double  netKBps{};   // placeholder (0 for now)
    bool    isApp{};     // heuristic classification (UI apps vs background)
};

class PlatformAdapter {
public:
    PlatformAdapter();

    // Existing
    SystemMetrics           pollMetrics();
    QVector<ProcessInfo>    listProcesses() const;
    bool                    terminateProcess(qint64 pid, bool force);
    bool                    processExists(qint64 pid) const;

private:
    // CPU ticks for aggregate %
    bool     readCpuTicks(CpuTicks& out) const;
    CpuTicks prev_{};
    bool     havePrev_ = false;

#if defined(Q_OS_MAC)
    // Per-core CPU
    bool readCpuPerCore(QVector<double>& out);
    // Swap totals
    bool readSwap(quint64& used, quint64& total);
    // Disk capacity per mount (r/w rates optional)
    bool readDisks(QVector<DiskStat>& out);
    // Per-interface rx/tx rates + names
    bool readNets(QVector<NetStat>& out);
#elif defined(Q_OS_LINUX)
    bool readCpuPerCore(QVector<double>& out);
    bool readSwap(quint64& used, quint64& total);
    bool readDisks(QVector<DiskStat>& out);
    bool readNets(QVector<NetStat>& out);
#else
    // Stubs will return false on Windows for now (safe)
    bool readCpuPerCore(QVector<double>&) { return false; }
    bool readSwap(quint64&, quint64&)     { return false; }
    bool readDisks(QVector<DiskStat>&)    { return false; }
    bool readNets(QVector<NetStat>&)      { return false; }
#endif

    // Rate computation helpers
    QElapsedTimer lastTick_;                 // wall time between polls
    // Per-interface byte counters to compute KB/s
    QHash<QString, QPair<quint64,quint64>> prevIfBytes_; // name -> (rx, tx)
    // Per-device page counters (macOS fallback) / diskstats (Linux)
    QHash<QString, QPair<quint64,quint64>> prevDiskIO_;  // name -> (rBytes, wBytes)
    double lastIntervalSecs_ = 1.0;
};
