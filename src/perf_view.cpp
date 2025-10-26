#include "perf_view.h"

#include <QGridLayout>
#include <QVBoxLayout>
#include <QFont>
#include <QPainter>

#include <algorithm>
#include <cmath>

#include "chart_utils.h"

PerfView::PerfView(QWidget* parent) : QWidget(parent)
{
    auto* grid = new QGridLayout(this);

    // Baseline ranges per metric so charts start sensible
    mem_.maxY  = 16.0;
    disk_.maxY = 64.0;
    net_.maxY  = 32.0;

    // Create four mini-panels
    initPane(cpu_,  tr("CPU %"), tr("CPU (%)"));
    initPane(mem_,  tr("Memory %"), tr("Memory (%)"));
    initPane(disk_, tr("Disk KB/s"), tr("KB/s"));
    initPane(net_,  tr("Network KB/s"), tr("KB/s"));

    auto makeCell = [&](Pane& p) {
        auto* cell = new QWidget(this);
        auto* v    = new QVBoxLayout(cell);
        v->setContentsMargins(6, 6, 6, 6);
        v->addWidget(p.label);
        p.view = new QChartView(p.chart, cell);
        p.view->setRenderHint(QPainter::Antialiasing);
        v->addWidget(p.view, 1);
        return cell;
    };

    grid->addWidget(makeCell(cpu_),  0, 0);
    grid->addWidget(makeCell(mem_),  0, 1);
    grid->addWidget(makeCell(disk_), 1, 0);
    grid->addWidget(makeCell(net_),  1, 1);
}

void PerfView::setActive(bool on) { active_ = on; }

void PerfView::appendCpuPoint(double cpu)
{
    if (!active_) return;
    appendPoint(cpu_, cpu);
    cpu_.label->setText(QString("now: %1 %").arg(cpu, 0, 'f', 1));
}

void PerfView::onMetrics(const SystemMetrics& m)
{
    if (!active_) return;

    // CPU
    appendPoint(cpu_, m.cpuPercent);
    cpu_.label->setText(QString("now: %1 %").arg(m.cpuPercent, 0, 'f', 1));

    // Memory %
    const double memPct = (m.memTotal > 0)
        ? (100.0 * double(m.memUsed) / double(m.memTotal))
        : 0.0;
    appendPoint(mem_, memPct);
    mem_.label->setText(QString("now: %1 %").arg(memPct, 0, 'f', 1));

    // Disk / Net KB/s
    appendPoint(disk_, m.diskKBps);
    disk_.label->setText(QString("now: %1 KB/s").arg(m.diskKBps, 0, 'f', 1));

    appendPoint(net_, m.netKBps);
    net_.label->setText(QString("now: %1 KB/s").arg(m.netKBps, 0, 'f', 1));
}

void PerfView::retint(const QPalette& pal)
{
    const bool dark = ChartsUtil::isDarkPalette(pal);
    auto recolor = [&](Pane& pane) {
        if (!pane.series || !pane.area || !pane.chart) return;
        ChartsUtil::recolorSeries(pane.series, pane.area, pal, dark);
        ChartsUtil::applyAxes(pane.chart, tr("time (s)"), pane.yTitle, dark);
    };
    recolor(cpu_);
    recolor(mem_);
    recolor(disk_);
    recolor(net_);
}

void PerfView::forEachChartView(const std::function<void(QChartView*)>& fn)
{
    if (!fn) return;
    auto apply = [&](Pane& pane) {
        if (pane.view) fn(pane.view);
    };
    apply(cpu_);
    apply(mem_);
    apply(disk_);
    apply(net_);
}

// ---------- internals ----------

void PerfView::initPane(Pane& p, const QString& title, const QString& yTitle)
{
    p.series = new QLineSeries(this);
    p.series->setName(title);

    p.chart  = new QChart();
    p.chart->legend()->hide();
    p.chart->setTitle(title);

    const bool dark = ChartsUtil::isDarkPalette(palette());
    p.area = ChartsUtil::makeFilledSeries(p.series, palette(), dark);
    p.chart->addSeries(p.area);
    p.chart->addSeries(p.series);

    p.x = new QValueAxis();
    p.x->setLabelsVisible(false);
    p.x->setTickCount(6);
    p.chart->addAxis(p.x, Qt::AlignBottom);
    p.area->attachAxis(p.x);
    p.series->attachAxis(p.x);

    p.y = new QValueAxis();
    p.y->setRange(0.0, p.maxY);
    p.chart->addAxis(p.y, Qt::AlignLeft);
    p.area->attachAxis(p.y);
    p.series->attachAxis(p.y);

    p.yTitle = yTitle;
    ChartsUtil::applyAxes(p.chart, tr("time (s)"), yTitle, dark);

    p.label = new QLabel("now: --", this);
    QFont f = p.label->font();
    f.setPointSizeF(f.pointSizeF() + 1);
    f.setBold(true);
    p.label->setFont(f);
}

void PerfView::appendPoint(Pane& p, double value)
{
    if (!p.series || !p.area || !p.x || !p.y) return;

    auto* lower = static_cast<QLineSeries*>(p.area->lowerSeries());
    if (!lower) return;

    const qreal x = p.xval;
    lower->append(x, 0.0);
    p.series->append(x, value);
    p.xval += 1.0;

    if (p.series->count() > p.maxPoints) {
        const int removeCount = p.series->count() - p.maxPoints;
        p.series->removePoints(0, removeCount);
        lower->removePoints(0, removeCount);
    }

    const qreal left  = std::max<qreal>(0.0, p.xval - p.maxPoints);
    const qreal right = std::max<qreal>(p.maxPoints, p.xval);
    p.x->setRange(left, right);

    const auto pts = p.series->points();
    double maxSeen = 0.0;
    for (const auto& pt : pts) maxSeen = std::max(maxSeen, double(pt.y()));
    const double targetMax = std::max(10.0, maxSeen * 1.15);
    if (std::abs(targetMax - p.maxY) / std::max(1.0, p.maxY) > 0.2) {
        p.maxY = targetMax;
        p.y->setRange(0.0, p.maxY);
    }
}
