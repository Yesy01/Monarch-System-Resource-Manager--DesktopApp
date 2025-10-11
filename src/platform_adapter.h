#pragma once
#include <QVector>
#include <QDateTime>
#include <QElapsedTimer>
#include <QString>
#include <QtGlobal>

struct ProcessInfo {
    qint64  pid{};
    QString name;
    double  cpuPercent{};
    quint64 memBytes{};
};

struct SystemMetrics {
    QDateTime timestamp;
    double    cpuPercent{};
    quint64   memUsed{};
    quint64   memTotal{};
    double    netKBps{};
    double    diskKBps{};
};

class PlatformAdapter {
public:
    PlatformAdapter();                  // <-- declaration only
    SystemMetrics         pollMetrics();
    QVector<ProcessInfo>  listProcesses() const;
    bool                  terminateProcess(qint64 pid, bool force);
    bool                  processExists(qint64 pid) const;

#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    struct CpuTicks {
        quint64 user{}, sys{}, idle{}, nice{}, iowait{}, irq{}, softirq{}, steal{};
    };
    bool readCpuTicks(CpuTicks& out) const;
#endif

private:
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    CpuTicks prev_{};
    bool     havePrev_ = false;
#endif

    QElapsedTimer lastTick_;
    quint64 prevRx_ = 0, prevTx_ = 0;
    quint64 prevPageins_ = 0, prevPageouts_ = 0;
};
