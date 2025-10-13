// src/chart_utils.h
#pragma once

#include <QPalette>
#include <QPen>

#include <QtCharts/qchartglobal.h>
#include <QtCharts/QAreaSeries>
#include <QtCharts/QLineSeries>
#include <QtCharts/QChart>

#ifdef QT_CHARTS_USE_NAMESPACE
QT_CHARTS_USE_NAMESPACE
#endif

namespace ChartsUtil {

inline QAreaSeries* makeFilledSeries(QLineSeries* line, const QPalette& pal)
{
    auto* baseline = new QLineSeries();  // y = 0 baseline
    auto* area     = new QAreaSeries(line, baseline);

    QColor stroke = pal.highlight().color();
    stroke.setAlpha(220);

    QColor fill = stroke;
    fill.setAlpha(60);

    QPen pen(stroke);
    pen.setWidthF(1.5);

    line->setPen(pen);
    area->setPen(Qt::NoPen);
    area->setBrush(fill);

    return area;
}

} // namespace ChartsUtil
