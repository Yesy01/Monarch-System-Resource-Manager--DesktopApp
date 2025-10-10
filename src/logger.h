#pragma once
#include <QString>
#include "platform_adapter.h"

class Logger {
public:
    Logger();
    void appendCsv(const SystemMetrics& m);
private:
    QString csvPath_;
    bool headerWritten_{false};
    void ensureHeader();
};
