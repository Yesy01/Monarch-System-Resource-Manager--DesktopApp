#include "disk_view.h"
#include <QVBoxLayout>
#include <numeric>

DiskView::DiskView(QWidget* parent) : QWidget(parent) {
    seriesRW_ = new QtCharts::QLineSeries(this);
    seriesRW_->setName("KB/s (R+W)");
    chart_  = new QtCharts::QChart();
    chart_->addSeries(seriesRW_);
    chart_->legend()->show();

    xAxis_ = new QtCharts::QValueAxis(); xAxis_->setTickCount(6);
    yAxis_ = new QtCharts::QValueAxis(); yAxis_->setRange(0, 1000); // will auto-scale
    chart_->addAxis(xAxis_, Qt::AlignBottom);
    chart_->addAxis(yAxis_, Qt::AlignLeft);
    seriesRW_->attachAxis(xAxis_);
    seriesRW_->attachAxis(yAxis_);
    xAxis_->setRange(0, maxPoints_);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0,0,0,0);
    v->addWidget(new QtCharts::QChartView(chart_));
}

void DiskView::updateFrom(const SystemMetrics& m) {
    double total = 0.0;
    for (const auto& d : m.disks) total += (d.rKBps + d.wKBps);
    seriesRW_->append(x_++, total);
    if (total > yAxis_->max()) yAxis_->setMax(total * 1.2);
    if (x_ > maxPoints_) { seriesRW_->remove(0); xAxis_->setRange(x_-maxPoints_, x_); }
}
