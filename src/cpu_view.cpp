#include "cpu_view.h"
#include "platform_adapter.h"    // for SystemMetrics

#include <QAbstractItemView>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>

#include <algorithm>

// Qt Charts headers (must be included BEFORE using the types)
#include <QtCharts/QAreaSeries>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include <QPen>

#include "chart_utils.h"

CpuView::CpuView(QWidget* parent) : QWidget(parent)
{
    chart_  = new QChart();
    chart_->legend()->hide();

    series_ = new QLineSeries(this);
    series_->setName("CPU %");

    area_ = ChartsUtil::makeFilledSeries(series_, palette());
    chart_->addSeries(area_);
    chart_->addSeries(series_);

    x_ = new QValueAxis();
    x_->setLabelsVisible(false);
    x_->setTickCount(6);
    chart_->addAxis(x_, Qt::AlignBottom);
    area_->attachAxis(x_);
    series_->attachAxis(x_);

    y_ = new QValueAxis();
    y_->setRange(0.0, 100.0);
    chart_->addAxis(y_, Qt::AlignLeft);
    area_->attachAxis(y_);
    series_->attachAxis(y_);

    auto* lay  = new QVBoxLayout(this);
    auto* view = new QChartView(chart_, this);
    lay->addWidget(view);

    model_ = new QStandardItemModel(0, 2, this);
    model_->setHeaderData(0, Qt::Horizontal, "Core");
    model_->setHeaderData(1, Qt::Horizontal, "Usage (%)");

    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lay->addWidget(table_);
}

void CpuView::updateFrom(const SystemMetrics& m)
{
    if (!series_ || !area_) return;

    auto *lower = static_cast<QLineSeries *>(area_->lowerSeries());
    lower->append(xval_, 0.0);
    series_->append(xval_, m.cpuPercent);
    ++xval_;

    if (series_->count() > maxPoints_) {
        const int removeCount = series_->count() - maxPoints_;
        series_->removePoints(0, removeCount);
        lower->removePoints(0, removeCount);
    }

    if (x_) x_->setRange(std::max(0, xval_ - maxPoints_), xval_);

    // per-core table
    if (!model_) return;
    const int cores = m.cpuPerCore.size();
    model_->setRowCount(cores);
    for (int i = 0; i < cores; ++i) {
        model_->setData(model_->index(i, 0), QString("Core %1").arg(i));
        model_->setData(model_->index(i, 1), QString::number(m.cpuPerCore[i], 'f', 1));
        model_->setData(model_->index(i, 1), Qt::AlignRight, Qt::TextAlignmentRole);
    }
    if (table_) table_->setVisible(cores > 0);
}

void CpuView::retint(const QPalette &pal)
{
    if (!series_ || !area_) return;
    QColor stroke = pal.highlight().color();
    stroke.setAlpha(220);
    QColor fill = stroke;
    fill.setAlpha(60);
    QPen pen(stroke);
    pen.setWidthF(1.5);
    series_->setPen(pen);
    area_->setPen(Qt::NoPen);
    area_->setBrush(fill);
}
