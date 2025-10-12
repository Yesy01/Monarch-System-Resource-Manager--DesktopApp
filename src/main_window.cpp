#include "main_window.h"
#include <QTabWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTableView>
#include <QLineEdit>
#include <QLabel>
#include <QSortFilterProxyModel>
#include <QHeaderView>
#include <QStatusBar>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTimer>
#include <QShortcut>
#include <QKeySequence>
#include <QStyledItemDelegate>

namespace {

// Right-align numeric columns
class RightAlignDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem *opt, const QModelIndex &idx) const override {
        QStyledItemDelegate::initStyleOption(opt, idx);
        opt->displayAlignment = Qt::AlignRight | Qt::AlignVCenter;
    }
};

// Proxy that splits apps vs background using ProcessModel::IsAppRole
class AppKindProxy : public QSortFilterProxyModel {
public:
    explicit AppKindProxy(bool wantApps, QObject *parent = nullptr)
        : QSortFilterProxyModel(parent), wantApps_(wantApps) {}

protected:
    bool filterAcceptsRow(int srcRow, const QModelIndex &srcParent) const override {
        if (!sourceModel()) return true;
        const QModelIndex idx = sourceModel()->index(srcRow, ProcessModel::Name, srcParent);
        const bool isApp = sourceModel()->data(idx, ProcessModel::IsAppRole).toBool();
        return wantApps_ ? isApp : !isApp;
    }

private:
    bool wantApps_;
};

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Monarch - System Resource Monitor");

    // 1) Core objects FIRST (avoid nullptr in connect)
    collector_ = new Collector(this);

    // 2) Tabs & views
    tabs_ = new QTabWidget(this);
    setCentralWidget(tabs_);

    // CPU tab
    {
        auto *tab = new QWidget(this);
        auto *lay = new QVBoxLayout(tab);
        cpuView_ = new CpuView(tab);
        lay->addWidget(cpuView_);
        tabs_->addTab(tab, "CPU");
    }

    // Memory tab
    {
        auto *tab = new QWidget(this);
        auto *lay = new QVBoxLayout(tab);
        memView_ = new MemView(tab);
        lay->addWidget(memView_);
        tabs_->addTab(tab, "Memory");
    }

    // Disk tab
    {
        auto *tab = new QWidget(this);
        auto *lay = new QVBoxLayout(tab);
        diskView_ = new DiskView(tab);
        lay->addWidget(diskView_);
        tabs_->addTab(tab, "Disk");
    }

    // Network tab
    {
        auto *tab = new QWidget(this);
        auto *lay = new QVBoxLayout(tab);
        netView_ = new NetView(tab);
        lay->addWidget(netView_);
        tabs_->addTab(tab, "Network");
    }

    // Processes tab
    processesTab_ = new QWidget(this);
    {
        auto *pv = new QVBoxLayout(processesTab_);

        // Aggregate bar
        aggCpuLabel_ = new QLabel("CPU: -- %", processesTab_);
        aggMemLabel_ = new QLabel("Mem: -- / --", processesTab_);
        aggDiskLabel_ = new QLabel("Disk: -- KB/s", processesTab_);
        aggNetLabel_ = new QLabel("Net: -- KB/s", processesTab_);
        for (auto *l : {aggCpuLabel_, aggMemLabel_, aggDiskLabel_, aggNetLabel_})
            l->setStyleSheet("font-weight:600;");

        auto *agg = new QHBoxLayout();
        agg->addWidget(aggCpuLabel_); agg->addSpacing(16);
        agg->addWidget(aggMemLabel_); agg->addSpacing(16);
        agg->addWidget(aggDiskLabel_); agg->addSpacing(16);
        agg->addWidget(aggNetLabel_);
        agg->addStretch();
        pv->addLayout(agg);

        // Search
        auto *sr = new QHBoxLayout();
        search_ = new QLineEdit(processesTab_);
        search_->setPlaceholderText("Filter processes (name, pid)...");
        search_->setClearButtonEnabled(true);
        sr->addWidget(new QLabel("Search:"));
        sr->addWidget(search_);
        pv->addLayout(sr);
        new QShortcut(QKeySequence::Find, this, [this]{ search_->setFocus(); });

        // Model & proxies
        model_ = new ProcessModel(this);

        appsProxy_ = new AppKindProxy(/*wantApps*/ true, this);
        appsProxy_->setSourceModel(model_);
        appsProxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
        appsProxy_->setFilterKeyColumn(-1);
        appsProxy_->setSortRole(ProcessModel::SortRole);

        bgProxy_ = new AppKindProxy(/*wantApps*/ false, this);
        bgProxy_->setSourceModel(model_);
        bgProxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
        bgProxy_->setFilterKeyColumn(-1);
        bgProxy_->setSortRole(ProcessModel::SortRole);

        // Two subtabs
        auto *subTabs = new QTabWidget(processesTab_);

        auto makeTable = [&](QAbstractItemModel *m) {
            auto *tv = new QTableView();
            tv->setModel(m);
            tv->setSortingEnabled(true);
            tv->horizontalHeader()->setStretchLastSection(true);
            tv->verticalHeader()->setVisible(false);
            tv->setSelectionBehavior(QAbstractItemView::SelectRows);
            tv->setSelectionMode(QAbstractItemView::SingleSelection);
            tv->setAlternatingRowColors(true);
            tv->setContextMenuPolicy(Qt::CustomContextMenu);

            // widths
            tv->setColumnWidth(ProcessModel::PID, 90);
            tv->setColumnWidth(ProcessModel::Cpu, 90);
            tv->setColumnWidth(ProcessModel::Mem, 120);
            tv->setColumnWidth(ProcessModel::Disk, 110);
            tv->setColumnWidth(ProcessModel::Net, 120);

            // right-align numeric columns
            auto *num = new RightAlignDelegate(tv);
            tv->setItemDelegateForColumn(ProcessModel::PID,  num);
            tv->setItemDelegateForColumn(ProcessModel::Cpu,  num);
            tv->setItemDelegateForColumn(ProcessModel::Mem,  num);
            tv->setItemDelegateForColumn(ProcessModel::Disk, num);
            tv->setItemDelegateForColumn(ProcessModel::Net,  num);

            connect(tv, &QTableView::customContextMenuRequested,
                    this, &MainWindow::onTableContextMenu);

            return tv;
        };

        appsTable_ = makeTable(appsProxy_);
        bgTable_   = makeTable(bgProxy_);

        subTabs->addTab(appsTable_, "Applications");
        subTabs->addTab(bgTable_, "Background");
        pv->addWidget(subTabs);
    }
    tabs_->addTab(processesTab_, "Processes");

    // Performance tab
    {
        auto *perfTab = new QWidget(this);
        auto *perfLayout = new QVBoxLayout(perfTab);
        perfView_ = new PerfView(perfTab);
        perfLayout->addWidget(perfView_);
        tabs_->addTab(perfTab, "Performance");
    }

    // 3) Wire signals AFTER objects exist
    connect(collector_, &Collector::metricsReady, this, &MainWindow::onMetricsReady);
    connect(collector_, &Collector::processesReady, this, &MainWindow::onProcessesReady);
    connect(collector_, &Collector::metricsReady, perfView_, &PerfView::onMetrics);

    // Aggregate labels live update
    connect(collector_, &Collector::metricsReady, this, [this](const SystemMetrics &m) {
        aggCpuLabel_->setText(QString("CPU: %1 %").arg(QString::number(m.cpuPercent, 'f', 1)));
        aggMemLabel_->setText(QString("Mem: %1 / %2")
            .arg(QString::number(m.memUsed  / (1024.0*1024.0), 'f', 1) + " MiB")
            .arg(QString::number(m.memTotal / (1024.0*1024.0), 'f', 1) + " MiB"));
        aggDiskLabel_->setText(QString("Disk: %1 KB/s").arg(QString::number(m.diskKBps, 'f', 1)));
        aggNetLabel_->setText(QString("Net: %1 KB/s").arg(QString::number(m.netKBps,  'f', 1)));
    });

    // Search drives both proxies
    connect(search_, &QLineEdit::textChanged, this, [this](const QString &t){
        const QRegularExpression rx(QRegularExpression::escape(t),
                                    QRegularExpression::CaseInsensitiveOption);
        appsProxy_->setFilterRegularExpression(rx);
        bgProxy_->setFilterRegularExpression(rx);
    });

    // PerfView active only when visible
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int idx){
        const bool on = (tabs_->tabText(idx) == "Performance");
        if (perfView_) perfView_->setActive(on);
    });
    if (perfView_) // initial state
        perfView_->setActive(tabs_->tabText(tabs_->currentIndex()) == "Performance");

    // Status bar small metrics + platform hint
    cpuLabel_ = new QLabel("CPU: -- %", this);
    memLabel_ = new QLabel("Mem: -- / --", this);
    statusBar()->addPermanentWidget(cpuLabel_);
    statusBar()->addPermanentWidget(memLabel_);
#if defined(Q_OS_MAC)
    statusBar()->showMessage("macOS adapter (tick-delta CPU)");
#elif defined(Q_OS_LINUX)
    statusBar()->showMessage("Linux adapter (/proc + ps)");
#elif defined(Q_OS_WIN)
    statusBar()->showMessage("Windows adapter (PowerShell fast path)");
#else
    statusBar()->showMessage("Generic adapter (minimal)");
#endif

    // Start sampling
    collector_->start(1000);

    // Optional: default sort by CPU desc on both tables
    appsTable_->sortByColumn(ProcessModel::Cpu, Qt::DescendingOrder);
    bgTable_->sortByColumn(ProcessModel::Cpu, Qt::DescendingOrder);
}

void MainWindow::onMetricsReady(const SystemMetrics &m)
{
    cpuLabel_->setText(QString("CPU: %1 %").arg(QString::number(m.cpuPercent, 'f', 1)));
    const QString used = QString::number(m.memUsed / (1024.0 * 1024.0), 'f', 1) + " MiB";
    const QString tot  = QString::number(m.memTotal / (1024.0 * 1024.0), 'f', 1) + " MiB";
    memLabel_->setText(QString("Mem: %1 / %2").arg(used, tot));

    if (cpuView_)  cpuView_->updateFrom(m);
    if (memView_)  memView_->updateFrom(m);
    if (diskView_) diskView_->updateFrom(m);
    if (netView_)  netView_->updateFrom(m);
}

void MainWindow::onProcessesReady(const QVector<ProcessInfo> &list)
{
    model_->setProcesses(list);
}

qint64 MainWindow::selectedPid() const
{
    // Use the table that currently has focus; fall back to appsTable_
    const QTableView* tv = nullptr;
    if (appsTable_ && appsTable_->hasFocus()) tv = appsTable_;
    else if (bgTable_ && bgTable_->hasFocus()) tv = bgTable_;
    else tv = appsTable_;

    if (!tv || !tv->model()) return -1;

    const auto sel = tv->selectionModel()->selectedRows();
    if (sel.isEmpty()) return -1;

    const QModelIndex proxyIdx = sel.first();
    const QSortFilterProxyModel* proxy = qobject_cast<const QSortFilterProxyModel*>(tv->model());
    const QModelIndex srcIdx = proxy ? proxy->mapToSource(proxyIdx) : proxyIdx;
    if (!srcIdx.isValid()) return -1;

    const QModelIndex pidIdx = srcIdx.sibling(srcIdx.row(), ProcessModel::PID);
    bool ok = false;
    qint64 pid = model_->data(pidIdx, Qt::UserRole).toLongLong(&ok);
    if (!ok) pid = model_->data(pidIdx, Qt::DisplayRole).toLongLong(&ok);
    return ok ? pid : -1;
}

void MainWindow::onTableContextMenu(const QPoint &pos)
{
    // Determine which table sent the signal
    const auto *tv = qobject_cast<QTableView*>(sender());
    if (!tv) return;

    QMenu menu(this);
    QAction *terminate = menu.addAction("Terminate Process");
    connect(terminate, &QAction::triggered, this, &MainWindow::onTerminateSelected);
    menu.exec(tv->viewport()->mapToGlobal(pos));
}

void MainWindow::onTerminateSelected()
{
    const qint64 pid = selectedPid();
    if (pid < 0) return;

    const auto ret = QMessageBox::question(
        this, "Confirm Termination",
        QString("Send SIGTERM to PID %1? (Graceful attempt)").arg(pid),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    // Graceful first; escalates to force after 1.5s if still alive
    collector_->terminateWithTimeout(pid, 1500);
    statusBar()->showMessage(QString("Sent SIGTERM to %1").arg(pid), 2000);
}
