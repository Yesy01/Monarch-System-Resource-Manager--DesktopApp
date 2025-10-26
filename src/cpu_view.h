#pragma once

#include <QWidget>
#include <QTableView>
#include <QStandardItemModel>
#include <QPalette>

#include "platform_adapter.h"

class QChart;
class QLineSeries;
class QValueAxis;
class QChartView;
class QAreaSeries;

class CpuView : public QWidget
{
    Q_OBJECT
public:
    explicit CpuView(QWidget *parent = nullptr);
    void updateFrom(const SystemMetrics &m);
    void retint(const QPalette &pal);
    QChartView* chartView() const { return view_; }

private:
    QChart      *chart_{};
    QChartView  *view_{};
    QLineSeries *series_{};
    QAreaSeries *area_{};
    QValueAxis  *x_{};
    QValueAxis  *y_{};
    int    xval_{0};
    const int maxPoints_{300};

    QTableView          *table_{};
    QStandardItemModel  *model_{};
};
