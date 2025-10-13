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

class MemView : public QWidget
{
    Q_OBJECT
public:
    explicit MemView(QWidget *parent = nullptr);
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

    QLabel             *headline_{};
    QTableView         *table_{};
    QStandardItemModel *model_{};
};
