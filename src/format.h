#pragma once

#include <QtCore/QString>
#include <cmath>

inline QString fmtBytes(quint64 bytes)
{
    static const char *units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = static_cast<double>(bytes);
    int idx = 0;
    while (value >= 1024.0 && idx < 4) {
        value /= 1024.0;
        ++idx;
    }
    const int precision = (idx == 0) ? 0 : 1;
    return QString::number(value, 'f', precision) + ' ' + units[idx];
}

inline QString fmtKBps(double v)
{
    const int precision = (std::abs(v) < 10.0) ? 2 : 1;
    return QString::number(v, 'f', precision) + " KB/s";
}

inline QString fmtMiB(quint64 bytes)
{
    return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + " MiB";
}

inline QString fmtGiB(quint64 bytes)
{
    return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2) + " GiB";
}

inline QString fmtPercent(double v)
{
    return QString::number(v, 'f', 1) + " %";
}
