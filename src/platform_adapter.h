#pragma once
#include <QObject>
#include <QVector>
#include <QtGlobal>
#include <QString>
#include <QDateTime>
#include "process_model.h"

struct SystemMetrics {
    QDateTime timestamp;
    double    cpuPercent;   // 0..100
    quint64   memUsed;      // bytes
    quint64   memTotal;     // bytes
};
struct NetIf { QString name; double rxKBps=0, txKBps=0; };
struct DiskDev { QString name; double rKBps=0, wKBps=0; };

struct SystemMetrics {
    double cpuPercent = 0.0;
    quint64 memUsed = 0, memTotal = 0;
    QVector<NetIf> nets;
    QVector<DiskDev> disks;
};


class PlatformAdapter {
public:
    SystemMetrics pollMetrics();
    QVector<ProcessInfo> listProcesses();
    bool terminateProcess(qint64 pid, bool force=false);
    bool processExists(qint64 pid) const;

private:
#if defined(Q_OS_MAC)
    struct CpuTicks { quint64 user{}, sys{}, idle{}, nice{}; };
    bool readCpuTicks(CpuTicks& out) const;
    bool havePrev_{false};
    CpuTicks prev_{};
#elif defined(Q_OS_LINUX)
    struct CpuTicks { quint64 user{}, nice{}, sys{}, idle{}, iowait{}, irq{}, softirq{}, steal{}; };
    bool readCpuTicks(CpuTicks& out) const;
    bool havePrev_{false};
    CpuTicks prev_{};
#endif
};
