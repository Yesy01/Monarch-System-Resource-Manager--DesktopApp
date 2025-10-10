// platform_adapter.h
#pragma once
#include <QVector>
#include <QtGlobal>
#include <QString>
#include <QDateTime>
#include "process_model.h"

struct SystemMetrics {
    QDateTime timestamp;
    double    cpuPercent;
    quint64   memUsed;
    quint64   memTotal;
};

class PlatformAdapter {
public:
    SystemMetrics pollMetrics();
    QVector<ProcessInfo> listProcesses();
    bool terminateProcess(qint64 pid, bool force=false);
    bool processExists(qint64 pid) const;          // <-- ADD

private:
#ifdef __APPLE__
    struct CpuTicks { quint64 user{}, sys{}, idle{}, nice{}; };
    bool readCpuTicks(CpuTicks& out) const;        // <-- ADD
    bool havePrev_{false};
    CpuTicks prev_{};
#endif
};
