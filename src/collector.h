#pragma once
#include <QObject>
#include <QTimer>
#include <QString>
#include "platform_adapter.h"
#include "logger.h"

class Collector : public QObject
{
    Q_OBJECT
public:
    explicit Collector(QObject *parent = nullptr);
    void start(int intervalMs);
    bool terminateProcess(qint64 pid, bool force);
    bool terminateWithTimeout(qint64 pid, int timeoutMs, QString *error = nullptr);
    bool processExists(qint64 pid) const;
    void refreshNow();
    void setLoggingEnabled(bool on);
    bool loggingEnabled() const;
    void setInterval(int ms);
    int interval() const;
    QString lastError() const;

public Q_SLOTS:
    void requestImmediateSample();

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
