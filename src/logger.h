#pragma once
#include <QFile>
#include <QTextStream>
#include <QString>
#include "platform_adapter.h"  

struct SystemMetrics; // forward decl

class Logger
{
public:
    explicit Logger(const QString &path);
    ~Logger();

    void write(double cpuPercent, quint64 memUsed, quint64 memTotal);
    void write(const SystemMetrics &m) { write(m.cpuPercent, m.memUsed, m.memTotal); }

    void setEnabled(bool on) { enabled_ = on; }
    bool isEnabled() const { return enabled_; }

private:
    void ensureHeader();
    void maybeRotate(qint64 maxBytes);

    QFile file_;
    QTextStream out_;
    bool headerWritten_{false};
    bool enabled_{true};
    qint64 rotateThreshold_{8 * 1024 * 1024}; // 8 MB
};
