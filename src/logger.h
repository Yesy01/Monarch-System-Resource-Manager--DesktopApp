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
    void rotateIfNeeded();

    QFile file_;
    QTextStream out_;
    bool headerWritten_{false};
    bool enabled_{true};
    const qint64 maxBytes_{10 * 1024 * 1024}; // 10 MB
};
