#pragma once
#include <QWidget>
#include <QtCore/qobjectdefs.h>
#include <QLabel>

// Bring in the full Charts types so they're complete wherever this header is included.
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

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

public Q_SLOTS:
    void onMetrics(const SystemMetrics& m);

private:
    struct Pane {
        QLineSeries* series{};
        QChart*      chart{};
        QValueAxis*  x{};
        QValueAxis*  y{};
        QLabel*      label{};
        int     maxPoints = 60;     // seconds worth of points
        double  maxY      = 100.0;  // autoscale start
        qreal   xval      = 0.0;    // running x index
    };

    void initPane(Pane& p, const QString& title);
    void appendPoint(Pane& p, double value);

private:
    bool active_ = true;
    Pane cpu_;
    Pane mem_;
    Pane disk_;
    Pane net_;
};
