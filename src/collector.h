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
    bool processExists(qint64 pid) const;

signals:
    void metricsReady(const SystemMetrics &m);
    void processesReady(const QVector<ProcessInfo> &list);

private slots:
    void tick();

private:
    QTimer timer_;
    PlatformAdapter adapter_;
    Logger logger_{"metrics.csv"};
};
