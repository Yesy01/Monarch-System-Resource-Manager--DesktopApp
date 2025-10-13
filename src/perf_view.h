#pragma once
#include <QWidget>
#include <QtCore/qobjectdefs.h>
#include <QLabel>
#include <QString>
#include <QPalette>
#include <functional>

// Bring in the full Charts types so they're complete wherever this header is included.
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QAreaSeries>

// If this Qt puts Charts types in a namespace (e.g., QtCharts), bring them into scope.
// On your machine they appear to be in the global namespace already, so this is harmless.
#ifdef QT_CHARTS_NAMESPACE
using namespace QT_CHARTS_NAMESPACE;
#endif

#include "platform_adapter.h"  // SystemMetrics

class PerfView : public QWidget {
    Q_OBJECT
public:
    explicit PerfView(QWidget* parent = nullptr);

    void setActive(bool on);
    void appendCpuPoint(double cpu);
    void retint(const QPalette& pal);
    void forEachChartView(const std::function<void(QChartView*)>& fn);

public Q_SLOTS:
    void onMetrics(const SystemMetrics& m);

private:
    struct Pane {
        QLineSeries* series{};
        QAreaSeries* area{};
        QChart*      chart{};
        QValueAxis*  x{};
        QValueAxis*  y{};
        QLabel*      label{};
        QChartView*  view{};
        QString      yTitle;
        int     maxPoints = 60;     // seconds worth of points
        double  maxY      = 100.0;  // autoscale start
        qreal   xval      = 0.0;    // running x index
    };

    void initPane(Pane& p, const QString& title, const QString& yTitle);
    void appendPoint(Pane& p, double value);

private:
    bool active_ = true;
    Pane cpu_;
    Pane mem_;
    Pane disk_;
    Pane net_;
};
