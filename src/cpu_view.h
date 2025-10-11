#pragma once
#include <QWidget>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include "platform_adapter.h"

class CpuView : public QWidget {
    Q_OBJECT
public:
    explicit CpuView(QWidget* parent=nullptr);
    void updateFrom(const SystemMetrics& m);

private:
    QtCharts::QLineSeries* series_{};
    QtCharts::QChart*      chart_{};
    QtCharts::QValueAxis*  xAxis_{};
    QtCharts::QValueAxis*  yAxis_{};
    int x_ = 0;
    const int maxPoints_ = 300; // ~5min at 1Hz
};
