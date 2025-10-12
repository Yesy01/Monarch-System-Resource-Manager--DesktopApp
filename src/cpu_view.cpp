#include "cpu_view.h"
#include "platform_adapter.h"    // for SystemMetrics

#include <QAbstractItemView>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>

// Qt Charts headers (must be included BEFORE using the types)
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

CpuView::CpuView(QWidget* parent) : QWidget(parent)
{
    chart_  = new QChart();
    chart_->legend()->hide();

    series_ = new QLineSeries(this);
    series_->setName("CPU %");
    chart_->addSeries(series_);

    x_ = new QValueAxis();
    x_->setLabelsVisible(false);
    x_->setTickCount(6);
    chart_->addAxis(x_, Qt::AlignBottom);
    series_->attachAxis(x_);

    y_ = new QValueAxis();
    y_->setRange(0.0, 100.0);
    chart_->addAxis(y_, Qt::AlignLeft);
    series_->attachAxis(y_);

    auto* lay  = new QVBoxLayout(this);
    auto* view = new QChartView(chart_, this);
    lay->addWidget(view);

    model_ = new QStandardItemModel(0, 2, this);
    model_->setHeaderData(0, Qt::Horizontal, "Core");
    model_->setHeaderData(1, Qt::Horizontal, "Usage (%)");

    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lay->addWidget(table_);
}

void CpuView::updateFrom(const SystemMetrics& m)
{
    if (!series_) return;
    series_->append(xval_++, m.cpuPercent);  // keep your aggregate

    // Trim + keep x range moving
    auto pts = series_->points();            // Qt6: prefer points() over pointsVector()
    if (pts.size() > maxPoints_) {
        pts.remove(0, pts.size() - maxPoints_);
        // re-number x so axis stays small
        for (int i = 0; i < pts.size(); ++i) pts[i].setX(i);
        xval_ = pts.size();
        series_->replace(pts);
    }
    if (x_) x_->setRange(std::max(0, xval_ - maxPoints_), xval_);

    // per-core table
    if (!model_) return;
    const int cores = m.cpuPerCore.size();
    model_->setRowCount(cores);
    for (int i = 0; i < cores; ++i) {
        model_->setData(model_->index(i, 0), QString("Core %1").arg(i));
        model_->setData(model_->index(i, 1), QString::number(m.cpuPerCore[i], 'f', 1));
        model_->setData(model_->index(i, 1), Qt::AlignRight, Qt::TextAlignmentRole);
    }
    if (table_) table_->setVisible(cores > 0);
}
