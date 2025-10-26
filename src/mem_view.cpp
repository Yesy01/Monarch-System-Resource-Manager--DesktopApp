#include "mem_view.h"
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include <QAbstractItemView>
#include <QTableView>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <algorithm>

#include "chart_utils.h"
#include "format.h"

MemView::MemView(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);

    headline_ = new QLabel("RAM: -- / --   Swap: -- / --", this);
    headline_->setStyleSheet("font-weight:600;");
    lay->addWidget(headline_);

    series_ = new QLineSeries(this);
    series_->setName(tr("RAM used (GiB)"));
    chart_ = new QChart();
    chart_->legend()->hide();

    const bool dark = ChartsUtil::isDarkPalette(palette());
    area_ = ChartsUtil::makeFilledSeries(series_, palette(), dark);
    chart_->addSeries(area_);
    chart_->addSeries(series_);

    x_ = new QValueAxis(); x_->setLabelsVisible(false); x_->setTickCount(6);
    y_ = new QValueAxis(); y_->setRange(0.0, 16.0); // adjust at runtime
    chart_->addAxis(x_, Qt::AlignBottom);
    chart_->addAxis(y_, Qt::AlignLeft);
    area_->attachAxis(x_);
    area_->attachAxis(y_);
    series_->attachAxis(x_);
    series_->attachAxis(y_);
    ChartsUtil::applyAxes(chart_, tr("time (s)"), tr("GiB used"), dark);
    view_ = new QChartView(chart_, this);
    view_->setRenderHint(QPainter::Antialiasing);
    lay->addWidget(view_);

    model_ = new QStandardItemModel(0, 3, this);
    model_->setHeaderData(0, Qt::Horizontal, "Type");
    model_->setHeaderData(1, Qt::Horizontal, "Used");
    model_->setHeaderData(2, Qt::Horizontal, "Total");
    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lay->addWidget(table_);
}

void MemView::updateFrom(const SystemMetrics& m)
{
    // headline
    headline_->setText(QString("RAM: %1 / %2   Swap: %3 / %4")
        .arg(fmtGiB(m.memUsed), fmtGiB(m.memTotal),
             fmtGiB(m.memSwapUsed), fmtGiB(m.memSwapTotal)));

    // chart (GiB)
    if (!series_ || !area_) return;

    const double usedGiB = m.memUsed / (1024.0*1024.0*1024.0);
    auto *lower = static_cast<QLineSeries *>(area_->lowerSeries());
    lower->append(xval_, 0.0);
    series_->append(xval_, usedGiB);
    ++xval_;
    if (series_->count() > maxPoints_) {
        const int removeCount = series_->count() - maxPoints_;
        series_->removePoints(0, removeCount);
        lower->removePoints(0, removeCount);
    }
    if (x_) x_->setRange(std::max(0, xval_ - maxPoints_), xval_);

    y_->setRange(0.0, qMax(1.0, m.memTotal / (1024.0*1024.0*1024.0)));

    // table
    model_->setRowCount(2);
    model_->setData(model_->index(0,0), "RAM");
    model_->setData(model_->index(0,1), fmtMiB(m.memUsed));
    model_->setData(model_->index(0,2), fmtMiB(m.memTotal));

    model_->setData(model_->index(1,0), "Swap");
    model_->setData(model_->index(1,1), fmtMiB(m.memSwapUsed));
    model_->setData(model_->index(1,2), fmtMiB(m.memSwapTotal));

    for (int r = 0; r < 2; ++r)
        for (int c = 1; c < 3; ++c)
            model_->setData(model_->index(r, c),
                            QVariant::fromValue(Qt::Alignment(Qt::AlignRight | Qt::AlignVCenter)),
                            Qt::TextAlignmentRole);
}

void MemView::retint(const QPalette &pal)
{
    if (!series_ || !area_) return;
    const bool dark = ChartsUtil::isDarkPalette(pal);
    ChartsUtil::recolorSeries(series_, area_, pal, dark);
    ChartsUtil::applyAxes(chart_, tr("time (s)"), tr("GiB used"), dark);
}
