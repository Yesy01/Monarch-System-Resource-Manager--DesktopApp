#pragma once
#include <QWidget>
#include <QVBoxLayout>

// Qt Charts headers
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include "platform_adapter.h"

class CpuView : public QWidget
{
    Q_OBJECT
public:
    explicit CpuView(QWidget *parent = nullptr);
    void updateFrom(const SystemMetrics &m);

private:
    QLineSeries *series_{};
    QChart *chart_{};
    QValueAxis *xAxis_{};
    QValueAxis *yAxis_{};
    int x_ = 0;
    const int maxPoints_ = 300; // ~5min at 1Hz
};
