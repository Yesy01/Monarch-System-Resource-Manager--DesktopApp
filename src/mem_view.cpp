#include "mem_view.h"
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QChart>
#include <QVBoxLayout>

MemView::MemView(QWidget* parent) : QWidget(parent) {
    series_ = new QLineSeries(this);
    chart_  = new QChart();
    chart_->legend()->hide();
    chart_->addSeries(series_);

    xAxis_ = new QValueAxis(); xAxis_->setTickCount(6);
    yAxis_ = new QValueAxis(); yAxis_->setRange(0, 100);
    chart_->addAxis(xAxis_, Qt::AlignBottom);
    chart_->addAxis(yAxis_, Qt::AlignLeft);
    series_->attachAxis(xAxis_);
    series_->attachAxis(yAxis_);
    xAxis_->setRange(0, maxPoints_);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0,0,0,0);
    v->addWidget(new QChartView(chart_));
}

void MemView::updateFrom(const SystemMetrics& m) {
    double pct = (m.memTotal == 0) ? 0.0 : (100.0 * double(m.memUsed) / double(m.memTotal));
    series_->append(x_++, pct);
    if (x_ > maxPoints_) { series_->remove(0); xAxis_->setRange(x_-maxPoints_, x_); }
}
