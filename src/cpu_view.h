#pragma once

#include <QWidget>
#include <QTableView>
#include <QStandardItemModel>
#include <QLabel>

#include "platform_adapter.h"

class QChart;
class QLineSeries;
class QValueAxis;
class QChartView;

class CpuView : public QWidget
{
    Q_OBJECT
public:
    explicit CpuView(QWidget *parent = nullptr);
    void updateFrom(const SystemMetrics &m);

private:
    QChart      *chart_{};
    QLineSeries *series_{};
    QValueAxis  *x_{};
    QValueAxis  *y_{};
    int    xval_{0};
    const int maxPoints_{300};

    QTableView          *table_{};
    QStandardItemModel  *model_{};
};
