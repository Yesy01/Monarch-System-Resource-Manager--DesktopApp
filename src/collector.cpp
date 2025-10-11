#include "collector.h"

Collector::Collector(QObject *parent)
    : QObject(parent)
{
    connect(&timer_, &QTimer::timeout, this, &Collector::tick);
}

void Collector::start(int intervalMs)
{
    timer_.start(qMax(50, intervalMs)); // safety floor
}

void Collector::tick()
{
    // 1) metrics
    const SystemMetrics m = adapter_.pollMetrics();
    emit metricsReady(m);
    logger_.write(m.cpuPercent, m.memUsed, m.memTotal);

    // 2) process list
    const QVector<ProcessInfo> list = adapter_.listProcesses();
    emit processesReady(list);
}

bool Collector::terminateProcess(qint64 pid, bool force)
{
    return adapter_.terminateProcess(pid, force);
}

bool Collector::processExists(qint64 pid) const
{
    return adapter_.processExists(pid);
}
