#pragma once

#include <QWidget>
#include <QLabel>
#include <QTableView>
#include <QStandardItemModel>
#include <QPalette>

#include "platform_adapter.h"

class QChart;
class QChartView;
class QLineSeries;
class QAreaSeries;
class QValueAxis;

class DiskView : public QWidget
{
    Q_OBJECT
public:
    explicit DiskView(QWidget *parent = nullptr);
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

    QLabel               *now_{};
    QTableView           *table_{};
    QStandardItemModel   *model_{};

    int    xval_{0};
    int    maxPoints_{60};
    double maxY_{1024.0}; // start with 1 MB/s
};
