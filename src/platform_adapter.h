#pragma once
#include <QObject>
#include <QVector>
#include <QString>
#include <QDateTime>

struct ProcessInfo
{
    qint64 pid{};
    QString name;
    double cpuPercent{};
    quint64 memBytes{};
};

// metrics types
struct NetIf
{
    QString name;
    double rxKBps = 0.0, txKBps = 0.0;
};
struct DiskDev
{
    QString name;
    double rKBps = 0.0, wKBps = 0.0;
};

struct SystemMetrics
{
    QDateTime timestamp;
    double cpuPercent = 0.0;
    quint64 memUsed = 0;
    quint64 memTotal = 0;
    QVector<NetIf> nets;
    QVector<DiskDev> disks;
};

class PlatformAdapter
{
public:
    SystemMetrics pollMetrics(); // matches .cpp
    QVector<ProcessInfo> listProcesses() const; // matches .cpp
    bool terminateProcess(qint64 pid, bool force);
    bool processExists(qint64 pid) const;

private:
    struct CpuTicks
    {
        quint64 user{}, sys{}, idle{}, nice{};
    };
    bool readCpuTicks(CpuTicks &out) const;

    mutable CpuTicks prev_{};
    mutable bool havePrev_{false};
};
