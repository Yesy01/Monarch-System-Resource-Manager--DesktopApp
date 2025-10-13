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
#include <QObject>
#include <QPainter>
#include <QFileInfo>
#if defined(QT_FEATURE_storageinfo) && (QT_FEATURE_storageinfo > 0)
#include <QStorageInfo>
#endif
#include <algorithm>
#include <cmath>

#include "chart_utils.h"
#include "format.h"

namespace {

QString prettyMountLabel(const QString& path)
{
#if defined(QT_FEATURE_storageinfo) && (QT_FEATURE_storageinfo > 0)
    QStorageInfo info(path);
    QString label = info.displayName();
    if (label.isEmpty()) label = info.name();
    if (label.isEmpty()) {
        label = QFileInfo(path).fileName();
        if (label.isEmpty() && path == QStringLiteral("/"))
            label = QObject::tr("System");
    }
    return label;
#else
    QString label = QFileInfo(path).fileName();
    if (label.isEmpty() && path == QStringLiteral("/"))
        label = QObject::tr("System");
    return label;
#endif
}

} // namespace

DiskView::DiskView(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);

    now_ = new QLabel("now: --", this);
    now_->setStyleSheet("font-weight:600;");
    lay->addWidget(now_);

    chart_  = new QChart();
    chart_->legend()->hide();

    series_ = new QLineSeries(this);
    series_->setName(tr("Disk KB/s (R+W)"));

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

    model_ = new QStandardItemModel(0, 5, this);
    model_->setHeaderData(0, Qt::Horizontal, tr("Name"));
    model_->setHeaderData(1, Qt::Horizontal, tr("Read KB/s"));
    model_->setHeaderData(2, Qt::Horizontal, tr("Write KB/s"));
    model_->setHeaderData(3, Qt::Horizontal, tr("Used"));
    model_->setHeaderData(4, Qt::Horizontal, tr("Total"));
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
    now_->setText(QString("now: %1").arg(fmtKBps(m.diskKBps)));
    if (!series_ || !area_) return;

    auto *lower = static_cast<QLineSeries *>(area_->lowerSeries());
    lower->append(xval_, 0.0);
    series_->append(xval_, m.diskKBps);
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
    const double targetMax = std::max(64.0, maxSeen * 1.2);
    if (std::abs(targetMax - maxY_) / std::max(1.0, maxY_) > 0.25) {
        maxY_ = targetMax;
        y_->setRange(0.0, maxY_);
    }

    // table (per mount/device; r/w are 0.0 on macOS MVP)
    model_->setRowCount(m.disks.size());
    for (int i = 0; i < m.disks.size(); ++i) {
        const auto &d = m.disks[i];
        const QString label = prettyMountLabel(d.name);
        model_->setData(model_->index(i, 0), label);
        model_->setData(model_->index(i, 0), d.name, Qt::ToolTipRole);
#if defined(Q_OS_MAC)
        const QString readText  = QStringLiteral("—");
        const QString writeText = QStringLiteral("—");
        model_->setData(model_->index(i, 1), readText);
        model_->setData(model_->index(i, 2), writeText);
        model_->setData(model_->index(i, 1),
                        QStringLiteral("Per-device I/O rate not available on macOS (MVP)"),
                        Qt::ToolTipRole);
        model_->setData(model_->index(i, 2),
                        QStringLiteral("Per-device I/O rate not available on macOS (MVP)"),
                        Qt::ToolTipRole);
#else
        model_->setData(model_->index(i, 1), fmtKBps(d.rKBps));
        model_->setData(model_->index(i, 2), fmtKBps(d.wKBps));
        model_->setData(model_->index(i, 1), QStringLiteral("Read KB/s"), Qt::ToolTipRole);
        model_->setData(model_->index(i, 2), QStringLiteral("Write KB/s"), Qt::ToolTipRole);
#endif
        model_->setData(model_->index(i, 3), fmtGiB(d.used));
        model_->setData(model_->index(i, 4), fmtGiB(d.total));
        for (int c = 1; c <= 4; ++c)
            model_->setData(model_->index(i, c),
                            QVariant::fromValue(Qt::Alignment(Qt::AlignRight | Qt::AlignVCenter)),
                            Qt::TextAlignmentRole);
    }
    table_->setVisible(!m.disks.isEmpty());
}

void DiskView::retint(const QPalette &pal)
{
    if (!series_ || !area_) return;
    const bool dark = ChartsUtil::isDarkPalette(pal);
    ChartsUtil::recolorSeries(series_, area_, pal, dark);
    ChartsUtil::applyAxes(chart_, tr("time (s)"), tr("KB/s"), dark);
}
