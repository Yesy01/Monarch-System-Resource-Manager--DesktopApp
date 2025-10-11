#include "disk_view.h"
#include <QVBoxLayout>
#include <QPainter>

DiskView::DiskView(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);

    label_ = new QLabel("Disk: -- KB/s", this);
    QFont f = label_->font();
    f.setBold(true);
    label_->setFont(f);
    layout->addWidget(label_);

    series_ = new QLineSeries(this);
    series_->setName("KB/s (R+W)");

    chart_ = new QChart();
    chart_->legend()->hide();
    chart_->setTitle("Disk Throughput");
    chart_->addSeries(series_);

    xAxis_ = new QValueAxis();
    xAxis_->setLabelsVisible(false);
    xAxis_->setTickCount(6);
    chart_->addAxis(xAxis_, Qt::AlignBottom);
    series_->attachAxis(xAxis_);

    yAxis_ = new QValueAxis();
    yAxis_->setRange(0.0, maxY_);
    chart_->addAxis(yAxis_, Qt::AlignLeft);
    series_->attachAxis(yAxis_);

    view_ = new QChartView(chart_, this);
    view_->setRenderHint(QPainter::Antialiasing);
    layout->addWidget(view_, 1);
}

void DiskView::updateFrom(const SystemMetrics& m)
{
    const double total = m.diskKBps; // <-- aggregate field from your metrics
    label_->setText(QString("Disk: %1 KB/s").arg(total, 0, 'f', 1));

    series_->append(x_++, total);

    // Trim to maxPoints_
    auto pts = series_->points(); // modern API (replaces pointsVector)
    if (pts.size() > maxPoints_) {
        pts.pop_front();
        series_->replace(pts);
    }

    // Keep the x-window sliding
    const qreal left  = std::max<qreal>(0.0, x_ - maxPoints_);
    const qreal right = std::max<qreal>(qreal(maxPoints_), x_);
    xAxis_->setRange(left, right);

    // Light autoscale on Y
    double maxSeen = 0.0;
    for (const auto& pt : pts) maxSeen = std::max(maxSeen, double(pt.y()));
    const double targetMax = std::max(64.0, maxSeen * 1.2); // floor at 64 KB/s
    if (std::abs(targetMax - maxY_) / std::max(1.0, maxY_) > 0.25) {
        maxY_ = targetMax;
        yAxis_->setRange(0.0, maxY_);
    }
}
