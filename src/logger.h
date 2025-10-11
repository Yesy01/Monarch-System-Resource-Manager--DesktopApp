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

private:
    void ensureHeader();

    QFile file_;
    QTextStream out_;
    bool headerWritten_{false};
};
