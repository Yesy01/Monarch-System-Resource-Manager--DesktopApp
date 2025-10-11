#pragma once
#include <QString>
#include <QFile>
#include <QTextStream>

class Logger
{
public:
    explicit Logger(const QString &path);
    ~Logger();

    // Write one CSV row per tick
    void write(double cpuPercent, quint64 memUsed, quint64 memTotal);

private:
    void ensureHeader();

    QFile file_;
    QTextStream out_;
    bool headerWritten_{false};

    void write(const SystemMetrics &m)
    {
        write(m.cpuPercent, m.memUsed, m.memTotal);
    }
};
