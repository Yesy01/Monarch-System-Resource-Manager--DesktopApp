#pragma once

#include <QtCharts/qchartglobal.h>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QAreaSeries>
#include <QtCharts/QValueAxis>

#include <QPalette>
#include <QBrush>
#include <QPen>
#include <QString>

#ifdef QT_CHARTS_USE_NAMESPACE
QT_CHARTS_USE_NAMESPACE
#endif

namespace ChartsUtil {

inline bool isDarkPalette(const QPalette &pal)
{
    return pal.color(QPalette::Window).lightness() < 128;
}

inline QAreaSeries* makeFilledSeries(QLineSeries* line,
                                     const QPalette& pal,
                                     bool dark)
{
    auto *baseline = new QLineSeries();
    auto *area     = new QAreaSeries(line, baseline);
    QColor stroke  = pal.highlight().color();
    QColor fill    = stroke; fill.setAlpha(dark ? 60 : 80);

    QPen pen(stroke); pen.setWidthF(1.6);
    if (line) line->setPen(pen);
    area->setPen(Qt::NoPen);
    area->setBrush(QBrush(fill));
    return area;
}

inline QValueAxis* firstAxis(QChart* chart, Qt::Orientation orientation)
{
    if (!chart) return nullptr;
    const auto axes = chart->axes(orientation);
    for (auto* axis : axes) {
        if (auto* valueAxis = qobject_cast<QValueAxis*>(axis))
            return valueAxis;
    }
    return nullptr;
}

inline void applyAxes(QChart* chart,
                      const QString& xTitle,
                      const QString& yTitle,
                      bool dark)
{
    auto* axX = firstAxis(chart, Qt::Horizontal);
    auto* axY = firstAxis(chart, Qt::Vertical);

    if (axX) {
        axX->setTitleText(xTitle);
        axX->setTitleVisible(true);
    }

    if (axY) {
        axY->setTitleText(yTitle);
        axY->setTitleVisible(true);
    }

    const QColor grid = dark ? QColor(255,255,255,30) : QColor(0,0,0,30);
    if (axX) axX->setGridLineColor(grid);
    if (axY) axY->setGridLineColor(grid);

    if (chart) {
        chart->setBackgroundVisible(false);
        chart->setPlotAreaBackgroundVisible(false);
    }
}

inline void recolorSeries(QLineSeries* line,
                          QAreaSeries* area,
                          const QPalette& pal,
                          bool dark)
{
    QColor stroke  = pal.highlight().color();
    QColor fill    = stroke; fill.setAlpha(dark ? 60 : 80);
    QPen pen(stroke); pen.setWidthF(1.6);
    if (line) line->setPen(pen);
    if (area) { area->setPen(Qt::NoPen); area->setBrush(QBrush(fill)); }
}

} // namespace ChartsUtil
