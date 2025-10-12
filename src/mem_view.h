#pragma once

#include <QWidget>
#include <QLabel>
#include <QTableView>
#include <QStandardItemModel>

#include "platform_adapter.h"

class QChart;
class QChartView;
class QLineSeries;
class QValueAxis;

class MemView : public QWidget
{
    Q_OBJECT
public:
    explicit MemView(QWidget *parent = nullptr);
    void updateFrom(const SystemMetrics &m);

private:
    QChart      *chart_{};
    QLineSeries *series_{};
    QValueAxis  *x_{};
    QValueAxis  *y_{};
    int    xval_{0};
    const int maxPoints_{300};

    QLabel             *headline_{};
    QTableView         *table_{};
    QStandardItemModel *model_{};
};
