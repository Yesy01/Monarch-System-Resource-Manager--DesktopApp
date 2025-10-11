#include "perf_view.h"

#include <QGridLayout>
#include <QVBoxLayout>
#include <QFont>
#include <QPainter>

PerfView::PerfView(QWidget* parent) : QWidget(parent)
{
    auto* grid = new QGridLayout(this);

    // Create four mini-panels
    initPane(cpu_,  "CPU %");
    initPane(mem_,  "Memory %");
    initPane(disk_, "Disk KB/s");
    initPane(net_,  "Network KB/s");

    auto makeCell = [&](Pane& p) {
        auto* cell = new QWidget(this);
        auto* v    = new QVBoxLayout(cell);
        v->setContentsMargins(6, 6, 6, 6);
        v->addWidget(p.label);
        auto* view = new QChartView(p.chart, cell);
        view->setRenderHint(QPainter::Antialiasing);
        v->addWidget(view, 1);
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

// ---------- internals ----------

void PerfView::initPane(Pane& p, const QString& title)
{
    p.series = new QLineSeries(this);
    p.series->setName(title);

    p.chart  = new QChart();
    p.chart->legend()->hide();
    p.chart->setTitle(title);
    p.chart->addSeries(p.series);

    p.x = new QValueAxis();
    p.x->setLabelsVisible(false);
    p.x->setTickCount(6);
    p.chart->addAxis(p.x, Qt::AlignBottom);
    p.series->attachAxis(p.x);

    p.y = new QValueAxis();
    p.y->setRange(0.0, p.maxY);
    p.chart->addAxis(p.y, Qt::AlignLeft);
    p.series->attachAxis(p.y);

    p.label = new QLabel("now: --", this);
    QFont f = p.label->font();
    f.setPointSizeF(f.pointSizeF() + 1);
    f.setBold(true);
    p.label->setFont(f);
}

void PerfView::appendPoint(Pane& p, double value)
{
    p.series->append(p.xval++, value);

    auto pts = p.series->points();
    if (pts.size() > p.maxPoints) {
        pts.pop_front();
        p.series->replace(pts);
    }

    const qreal left  = std::max<qreal>(0.0, p.xval - p.maxPoints);
    const qreal right = std::max<qreal>(p.maxPoints, p.xval);
    p.x->setRange(left, right);

    double maxSeen = 0.0;
    for (const auto& pt : pts) maxSeen = std::max(maxSeen, double(pt.y()));
    const double targetMax = std::max(10.0, maxSeen * 1.15);
    if (std::abs(targetMax - p.maxY) / std::max(1.0, p.maxY) > 0.2) {
        p.maxY = targetMax;
        p.y->setRange(0.0, p.maxY);
    }
}
