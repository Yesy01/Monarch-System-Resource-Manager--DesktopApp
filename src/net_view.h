#pragma once
#include <QWidget>
#include <QLabel>

#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#ifdef QT_CHARTS_NAMESPACE
using namespace QT_CHARTS_NAMESPACE;
#endif

#include "platform_adapter.h" // SystemMetrics

class NetView : public QWidget {
    Q_OBJECT
public:
    explicit NetView(QWidget* parent = nullptr);
    void updateFrom(const SystemMetrics& m);

private:
    QChart*      chart_{};
    QChartView*  view_{};
    QLineSeries* series_{};
    QValueAxis*  xAxis_{};
    QValueAxis*  yAxis_{};
    QLabel*      label_{};

    int   maxPoints_ = 60;
    qreal x_         = 0.0;
    double maxY_     = 256.0; // start with 256 KB/s
};
