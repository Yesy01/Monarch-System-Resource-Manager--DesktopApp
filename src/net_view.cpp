#include "net_view.h"
#include <QtCharts/QAreaSeries>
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
#include <QPainter>
#include <algorithm>
#include <cmath>

#include "chart_utils.h"
#include "format.h"

NetView::NetView(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);

    now_ = new QLabel("now: --", this);
    now_->setStyleSheet("font-weight:600;");
    lay->addWidget(now_);

    chart_ = new QChart();
    chart_->legend()->hide();

    series_ = new QLineSeries(this);
    series_->setName("Net KB/s (RX+TX)");

    const bool dark = ChartsUtil::isDarkPalette(palette());
    area_ = ChartsUtil::makeFilledSeries(series_, palette(), dark);
    chart_->addSeries(area_);
    chart_->addSeries(series_);

    x_ = new QValueAxis();
    x_->setLabelsVisible(false);
    x_->setTickCount(6);
    chart_->addAxis(x_, Qt::AlignBottom);
    area_->attachAxis(x_);
    series_->attachAxis(x_);

    y_ = new QValueAxis();
    y_->setRange(0.0, maxY_);
    chart_->addAxis(y_, Qt::AlignLeft);
    area_->attachAxis(y_);
    series_->attachAxis(y_);

    ChartsUtil::applyAxes(chart_, tr("time (s)"), tr("KB/s"), dark);

    view_ = new QChartView(chart_, this);
    view_->setRenderHint(QPainter::Antialiasing);
    lay->addWidget(view_);

    model_ = new QStandardItemModel(0, 3, this);
    model_->setHeaderData(0, Qt::Horizontal, "Interface");
    model_->setHeaderData(1, Qt::Horizontal, "RX KB/s");
    model_->setHeaderData(2, Qt::Horizontal, "TX KB/s");
    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lay->addWidget(table_);
}

void NetView::updateFrom(const SystemMetrics& m)
{
    // chart
    if (!series_ || !area_) return;

    now_->setText(QString("now: %1").arg(fmtKBps(m.netKBps)));
    auto *lower = static_cast<QLineSeries *>(area_->lowerSeries());
    lower->append(xval_, 0.0);
    series_->append(xval_, m.netKBps);
    ++xval_;

    if (series_->count() > maxPoints_) {
        const int removeCount = series_->count() - maxPoints_;
        series_->removePoints(0, removeCount);
        lower->removePoints(0, removeCount);
    }

    if (x_) x_->setRange(std::max(0, xval_ - maxPoints_), xval_);

    auto pts = series_->points();

    double maxSeen = 0.0;
    for (const auto& pt : pts) maxSeen = std::max(maxSeen, double(pt.y()));
    const double targetMax = std::max(32.0, maxSeen * 1.2);
    if (std::abs(targetMax - maxY_) / std::max(1.0, maxY_) > 0.25) {
        maxY_ = targetMax;
        y_->setRange(0.0, maxY_);
    }

    // table
    model_->setRowCount(m.nets.size());
    for (int i = 0; i < m.nets.size(); ++i) {
        const auto &n = m.nets[i];
        model_->setData(model_->index(i, 0), n.name);
        model_->setData(model_->index(i, 1), fmtKBps(n.rxKBps));
        model_->setData(model_->index(i, 2), fmtKBps(n.txKBps));
        model_->setData(model_->index(i, 1),
                        QString("Total RX: %1").arg(fmtBytes(n.rxBytes)),
                        Qt::ToolTipRole);
        model_->setData(model_->index(i, 2),
                        QString("Total TX: %1").arg(fmtBytes(n.txBytes)),
                        Qt::ToolTipRole);
        for (int c = 1; c <= 2; ++c)
            model_->setData(model_->index(i, c),
                            QVariant::fromValue(Qt::Alignment(Qt::AlignRight | Qt::AlignVCenter)),
                            Qt::TextAlignmentRole);
    }
    table_->setVisible(!m.nets.isEmpty());
}

void NetView::retint(const QPalette &pal)
{
    if (!series_ || !area_) return;
    const bool dark = ChartsUtil::isDarkPalette(pal);
    ChartsUtil::recolorSeries(series_, area_, pal, dark);
    ChartsUtil::applyAxes(chart_, tr("time (s)"), tr("KB/s"), dark);
}
