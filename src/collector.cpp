#include "collector.h"
#include "platform_adapter.h"
#include <QObject>
#include <QTimer>
#include <QVector>

Collector::Collector(QObject *parent)
    : QObject(parent), logger_("metrics.csv")
{
    connect(&timer_, &QTimer::timeout, this, &Collector::tick);
}

void Collector::start(int intervalMs)
{
    timer_.start(intervalMs);
}

void Collector::tick()
{
    const SystemMetrics m = adapter_.pollMetrics();
    Q_EMIT metricsReady(m);

    const QVector<ProcessInfo> list = adapter_.listProcesses();
    Q_EMIT processesReady(list);

    logger_.write(m);
}

bool Collector::terminateProcess(qint64 pid, bool force)
{
    return adapter_.terminateProcess(pid, force);
}

void Collector::terminateWithTimeout(qint64 pid, int timeoutMs)
{
    // Try graceful first; if it fails, schedule a forced kill.
    if (!adapter_.terminateProcess(pid, /*force=*/false))
    {
        pendingPid_ = pid;
        QTimer::singleShot(timeoutMs, this, &Collector::onEscalateKill);
    }
}

void Collector::onEscalateKill()
{
    if (pendingPid_ < 0)
        return;
    const qint64 pid = pendingPid_;
    pendingPid_ = -1;
    adapter_.terminateProcess(pid, /*force=*/true);
}
bool Collector::processExists(qint64 pid) const
{
    // Query current list and scan for pid
    const QVector<ProcessInfo> list = adapter_.listProcesses();
    for (const auto &p : list)
    {
        if (p.pid == pid)
            return true;
    }
    return false;
}