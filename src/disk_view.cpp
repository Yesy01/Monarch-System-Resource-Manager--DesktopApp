#include "disk_view.h"
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include <QAbstractItemView>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>
#include <QLabel>
#include <algorithm>
#include <cmath>

static QString bytesToGiB(quint64 b) { return QString::number(b / (1024.0*1024.0*1024.0), 'f', 2) + " GiB"; }

DiskView::DiskView(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);

    now_ = new QLabel("now: -- KB/s", this);
    now_->setStyleSheet("font-weight:600;");
    lay->addWidget(now_);

    chart_  = new QChart();
    chart_->legend()->hide();

    series_ = new QLineSeries(this);
    series_->setName("Disk KB/s (R+W)");
    chart_->addSeries(series_);

    x_ = new QValueAxis();
    x_->setLabelsVisible(false);
    x_->setTickCount(6);
    chart_->addAxis(x_, Qt::AlignBottom);
    series_->attachAxis(x_);

    y_ = new QValueAxis();
    y_->setRange(0.0, maxY_);
    chart_->addAxis(y_, Qt::AlignLeft);
    series_->attachAxis(y_);

    view_ = new QChartView(chart_, this);
    lay->addWidget(view_);

    model_ = new QStandardItemModel(0, 5, this);
    model_->setHeaderData(0, Qt::Horizontal, "Device/Mount");
    model_->setHeaderData(1, Qt::Horizontal, "Read KB/s");
    model_->setHeaderData(2, Qt::Horizontal, "Write KB/s");
    model_->setHeaderData(3, Qt::Horizontal, "Used");
    model_->setHeaderData(4, Qt::Horizontal, "Total");
    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lay->addWidget(table_);
}

void DiskView::updateFrom(const SystemMetrics& m)
{
    // chart
    now_->setText(QString("now: %1 KB/s").arg(QString::number(m.diskKBps, 'f', 1)));
    series_->append(xval_++, m.diskKBps);
    auto pts = series_->points();
    if (pts.size() > maxPoints_) {
        pts.erase(pts.begin());
        series_->replace(pts);
        x_->setRange(xval_ - maxPoints_, xval_);
        pts = series_->points();
    } else {
        x_->setRange(std::max(0, xval_ - maxPoints_), xval_);
    }

    double maxSeen = 0.0;
    for (const auto& pt : pts) maxSeen = std::max(maxSeen, double(pt.y()));
    const double targetMax = std::max(64.0, maxSeen * 1.2);
    if (std::abs(targetMax - maxY_) / std::max(1.0, maxY_) > 0.25) {
        maxY_ = targetMax;
        y_->setRange(0.0, maxY_);
    }

    // table (per mount/device; r/w are 0.0 on macOS MVP)
    model_->setRowCount(m.disks.size());
    for (int i=0;i<m.disks.size();++i) {
        const auto& d = m.disks[i];
        model_->setData(model_->index(i,0), d.name);
        model_->setData(model_->index(i,1), QString::number(d.rKBps, 'f', 1));
        model_->setData(model_->index(i,2), QString::number(d.wKBps, 'f', 1));
        model_->setData(model_->index(i,3), bytesToGiB(d.used));
        model_->setData(model_->index(i,4), bytesToGiB(d.total));
        for (int c=1;c<=4;++c)
            model_->setData(model_->index(i,c), Qt::AlignRight, Qt::TextAlignmentRole);
    }
    table_->setVisible(!m.disks.isEmpty());
}
