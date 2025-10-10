#include "logger.h"
#include <QFile>
#include <QTextStream>
#include <QCoreApplication>
#include <QDir>

Logger::Logger() {
    // Write at repo root if running from build/ (one level up)
    QDir dir(QCoreApplication::applicationDirPath());
    if (dir.dirName() == "build" || dir.dirName().startsWith("cmake-build")) {
        dir.cdUp();
    }
    csvPath_ = dir.filePath("metrics.csv");
}

void Logger::ensureHeader() {
    if (headerWritten_) return;
    QFile f(csvPath_);
    if (!f.exists()) {
        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream ts(&f);
            ts << "timestamp,cpu_percent,mem_used_bytes,mem_total_bytes\n";
            f.close();
        }
    }
    headerWritten_ = true;
}

void Logger::appendCsv(const SystemMetrics& m) {
    ensureHeader();
    QFile f(csvPath_);
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream ts(&f);
        ts << m.timestamp.toString(Qt::ISODate) << ","
           << m.cpuPercent << ","
           << m.memUsed << ","
           << m.memTotal << "\n";
    }
}
