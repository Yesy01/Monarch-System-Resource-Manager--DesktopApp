#pragma once
#include <QObject>
#include <QTimer>
#include "platform_adapter.h"
#include "logger.h"

class Collector : public QObject
{
    Q_OBJECT
public:
    explicit Collector(QObject *parent = nullptr);
    void start(int intervalMs);
    bool terminateProcess(qint64 pid, bool force);
    void terminateWithTimeout(qint64 pid, int timeoutMs);
    bool processExists(qint64 pid) const;

Q_SIGNALS:
    void metricsReady(const SystemMetrics &m);
    void processesReady(const QVector<ProcessInfo> &list);

private Q_SLOTS:
    void tick();
    void onEscalateKill();

private:
    QTimer timer_;
    PlatformAdapter adapter_;
    Logger logger_;
    qint64 pendingPid_{-1};
};
