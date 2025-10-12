#include "mem_view.h"
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include <QAbstractItemView>
#include <QTableView>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QLabel>

static QString bytesToMiB(quint64 b) { return QString::number(b / (1024.0*1024.0), 'f', 1) + " MiB"; }
static QString bytesToGiB(quint64 b) { return QString::number(b / (1024.0*1024.0*1024.0), 'f', 2) + " GiB"; }

MemView::MemView(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);

    headline_ = new QLabel("RAM: -- / --   Swap: -- / --", this);
    headline_->setStyleSheet("font-weight:600;");
    lay->addWidget(headline_);

    series_ = new QLineSeries(this);
    series_->setName("RAM used (GiB)");
    chart_ = new QChart();
    chart_->legend()->hide();
    chart_->addSeries(series_);
    x_ = new QValueAxis(); x_->setLabelsVisible(false); x_->setTickCount(6);
    y_ = new QValueAxis(); y_->setRange(0.0, 16.0); // adjust at runtime
    chart_->addAxis(x_, Qt::AlignBottom);
    chart_->addAxis(y_, Qt::AlignLeft);
    series_->attachAxis(x_);
    series_->attachAxis(y_);
    lay->addWidget(new QChartView(chart_, this));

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
        .arg(bytesToGiB(m.memUsed), bytesToGiB(m.memTotal),
             bytesToGiB(m.memSwapUsed), bytesToGiB(m.memSwapTotal)));

    // chart (GiB)
    const double usedGiB = m.memUsed / (1024.0*1024.0*1024.0);
    series_->append(xval_++, usedGiB);
    if (xval_ > maxPoints_) {
        auto pts = series_->points();
        pts.erase(pts.begin());
        series_->replace(pts);
        x_->setRange(xval_ - maxPoints_, xval_);
    }
    y_->setRange(0.0, qMax(1.0, m.memTotal / (1024.0*1024.0*1024.0)));

    // table
    model_->setRowCount(2);
    model_->setData(model_->index(0,0), "RAM");
    model_->setData(model_->index(0,1), bytesToMiB(m.memUsed));
    model_->setData(model_->index(0,2), bytesToMiB(m.memTotal));

    model_->setData(model_->index(1,0), "Swap");
    model_->setData(model_->index(1,1), bytesToMiB(m.memSwapUsed));
    model_->setData(model_->index(1,2), bytesToMiB(m.memSwapTotal));

    for (int r=0;r<2;++r)
        for (int c=1;c<3;++c)
            model_->setData(model_->index(r,c), Qt::AlignRight, Qt::TextAlignmentRole);
}
