#include "net_view.h"
#include <QVBoxLayout>

NetView::NetView(QWidget* parent) : QWidget(parent) {
    seriesKBps_ = new QtCharts::QLineSeries(this);
    seriesKBps_->setName("KB/s (RX+TX)");
    chart_  = new QtCharts::QChart();
    chart_->addSeries(seriesKBps_);
    chart_->legend()->show();

    xAxis_ = new QtCharts::QValueAxis(); xAxis_->setTickCount(6);
    yAxis_ = new QtCharts::QValueAxis(); yAxis_->setRange(0, 1000);
    chart_->addAxis(xAxis_, Qt::AlignBottom);
    chart_->addAxis(yAxis_, Qt::AlignLeft);
    seriesKBps_->attachAxis(xAxis_);
    seriesKBps_->attachAxis(yAxis_);
    xAxis_->setRange(0, maxPoints_);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0,0,0,0);
    v->addWidget(new QtCharts::QChartView(chart_));
}

void NetView::updateFrom(const SystemMetrics& m) {
    double total = 0.0;
    for (const auto& n : m.nets) total += (n.rxKBps + n.txKBps);
    seriesKBps_->append(x_++, total);
    if (total > yAxis_->max()) yAxis_->setMax(total * 1.2);
    if (x_ > maxPoints_) { seriesKBps_->remove(0); xAxis_->setRange(x_-maxPoints_, x_); }
}
