#include "disk_view.h"
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QChart>
#include <QVBoxLayout>


DiskView::DiskView(QWidget* parent) : QWidget(parent) {
    series_ = new QLineSeries(this);
    series_->setName("KB/s (R+W)");
    chart_  = new QChart();
    chart_->addSeries(series_);
    chart_->legend()->show();

    xAxis_ = new QValueAxis(); xAxis_->setTickCount(6);
    yAxis_ = new QValueAxis(); yAxis_->setRange(0, 1000); // will auto-scale
    chart_->addAxis(xAxis_, Qt::AlignBottom);
    chart_->addAxis(yAxis_, Qt::AlignLeft);
    series_->attachAxis(xAxis_);
    series_->attachAxis(yAxis_);
    xAxis_->setRange(0, maxPoints_);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0,0,0,0);
    v->addWidget(new QChartView(chart_));
}

void DiskView::updateFrom(const SystemMetrics& m) {
    double total = 0.0;
    for (const auto& d : m.disks) total += (d.rKBps + d.wKBps);
    series_->append(x_++, total);
    if (total > yAxis_->max()) yAxis_->setMax(total * 1.2);
    if (x_ > maxPoints_) { series_->remove(0); xAxis_->setRange(x_-maxPoints_, x_); }
}
