#include "perf_view.h"
#include <QVBoxLayout>
#include <QPainter>

PerfView::PerfView(QWidget* parent) : QWidget(parent) {
    series_ = new QLineSeries(this);

    chart_ = new QChart();
    chart_->addSeries(series_);
    chart_->legend()->hide();
    chart_->setTitle("CPU (last ~2 minutes)");

    xAxis_ = new QValueAxis();
    xAxis_->setLabelFormat("%d");
    xAxis_->setRange(0, maxPoints_);
    xAxis_->setTitleText("seconds");

    yAxis_ = new QValueAxis();
    yAxis_->setRange(0, 100);
    yAxis_->setTitleText("CPU %");

    chart_->addAxis(xAxis_, Qt::AlignBottom);
    chart_->addAxis(yAxis_, Qt::AlignLeft);
    series_->attachAxis(xAxis_);
    series_->attachAxis(yAxis_);

    view_ = new QChartView(chart_, this);
    view_->setRenderHint(QPainter::Antialiasing);

    auto *layout = new QVBoxLayout;
    layout->addWidget(view_);
    setLayout(layout);
}

void PerfView::setActive(bool on) { active_ = on; }

void PerfView::appendCpuPoint(double percent) {
    if (!active_) return;
    series_->append(x_++, percent);
    if (series_->count() > maxPoints_) {
        series_->removePoints(0, series_->count() - maxPoints_);
    }
    xAxis_->setRange(std::max<qint64>(0, x_ - maxPoints_), x_);
}
