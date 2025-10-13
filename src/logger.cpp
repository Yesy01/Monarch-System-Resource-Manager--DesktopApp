#include "logger.h"
#include <QFileInfo>
#include <QDateTime>

Logger::Logger(const QString &path) : file_(path)
{
    const bool exists = QFileInfo::exists(path);
    file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    out_.setDevice(&file_);
    if (!exists)
        ensureHeader();
    else
        headerWritten_ = true;
}

Logger::~Logger()
{
    out_.flush();
    file_.close();
}

void Logger::ensureHeader()
{
    if (headerWritten_)
        return;
    out_ << "timestamp,cpu_percent,mem_used_bytes,mem_total_bytes\n";
    out_.flush();
    headerWritten_ = true;
}

void Logger::write(double cpuPercent, quint64 memUsed, quint64 memTotal)
{
    if (!enabled_)
        return;
    maybeRotate(rotateThreshold_);
    if (!headerWritten_)
        ensureHeader();
    const QString ts = QDateTime::currentDateTime().toString(Qt::ISODate);
    out_ << ts << ',' << QString::number(cpuPercent, 'f', 1) << ','
         << QString::number(memUsed) << ',' << QString::number(memTotal) << '\n';
    out_.flush();
}

void Logger::maybeRotate(qint64 maxBytes)
{
    if (!file_.isOpen())
        return;
    if (file_.size() < maxBytes)
        return;

    out_.flush();
    const QString basePath = file_.fileName();
    file_.close();

    const QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QFile::rename(basePath, basePath + '.' + timestamp);

    file_.setFileName(basePath);
    file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    out_.setDevice(&file_);
    headerWritten_ = false;
    ensureHeader();
}
