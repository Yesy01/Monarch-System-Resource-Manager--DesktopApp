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
    timer_.setInterval(intervalMs);
    timer_.start();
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

bool Collector::terminateWithTimeout(qint64 pid, int timeoutMs, QString *error)
{
    if (!adapter_.terminateProcess(pid, /*force=*/false))
    {
        if (error) *error = adapter_.lastError();
        pendingPid_ = -1;
        return false;
    }

    pendingPid_ = pid;
    QTimer::singleShot(timeoutMs, this, &Collector::onEscalateKill);
    return true;
}

void Collector::refreshNow()
{
    tick();
}

void Collector::requestImmediateSample()
{
    tick();
}

void Collector::setLoggingEnabled(bool on)
{
    logger_.setEnabled(on);
}

bool Collector::loggingEnabled() const
{
    return logger_.isEnabled();
}

QString Collector::lastError() const
{
    return adapter_.lastError();
}

void Collector::setInterval(int ms)
{
    const bool running = timer_.isActive();
    timer_.setInterval(ms);
    if (running)
        timer_.start(ms);
}

int Collector::interval() const
{
    return timer_.interval();
}

void Collector::onEscalateKill()
{
    if (pendingPid_ < 0)
        return;
    const qint64 pid = pendingPid_;
    pendingPid_ = -1;
    if (adapter_.processExists(pid))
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
