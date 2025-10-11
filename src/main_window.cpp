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

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Monarch - System Resource Monitor");

    tabs_ = new QTabWidget(this);
    setCentralWidget(tabs_);

    // --- CPU tab ---
    auto *cpuTab = new QWidget(this);
    auto *cpuLay = new QVBoxLayout(cpuTab);
    cpuView_ = new CpuView(cpuTab);
    cpuLay->addWidget(cpuView_);
    tabs_->addTab(cpuTab, "CPU");

    // --- Memory tab ---
    auto *memTab = new QWidget(this);
    auto *memLay = new QVBoxLayout(memTab);
    memView_ = new MemView(memTab);
    memLay->addWidget(memView_);
    tabs_->addTab(memTab, "Memory");

    // --- Disk tab ---
    auto *diskTab = new QWidget(this);
    auto *diskLay = new QVBoxLayout(diskTab);
    diskView_ = new DiskView(diskTab);
    diskLay->addWidget(diskView_);
    tabs_->addTab(diskTab, "Disk");

    // --- Network tab ---
    auto *netTab = new QWidget(this);
    auto *netLay = new QVBoxLayout(netTab);
    netView_ = new NetView(netTab);
    netLay->addWidget(netView_);
    tabs_->addTab(netTab, "Network");

    // --- Processes tab ---
    processesTab_ = new QWidget(this);
    auto *vbox = new QVBoxLayout(processesTab_);
    auto *hbox = new QHBoxLayout();

    search_ = new QLineEdit(processesTab_);
    search_->setPlaceholderText("Filter processes (name, pid)...");
    hbox->addWidget(new QLabel("Search:"));
    hbox->addWidget(search_);
    vbox->addLayout(hbox);

    model_ = new ProcessModel(this);

    proxy_ = new QSortFilterProxyModel(this);
    proxy_->setSourceModel(model_);
    proxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy_->setFilterKeyColumn(-1);    // search all columns
    proxy_->setSortRole(Qt::UserRole); // model returns numeric-friendly roles

    table_ = new QTableView(processesTab_);
    table_->setModel(proxy_);
    table_->setSortingEnabled(true);
    table_->horizontalHeader()->setSortIndicatorShown(true);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table_, &QWidget::customContextMenuRequested,
            this, &MainWindow::onTableContextMenu);
    vbox->addWidget(table_);

    tabs_->addTab(processesTab_, "Processes");

    // --- Performance tab (overview) ---
    auto *perfTab = new QWidget(this);
    auto *perfLayout = new QVBoxLayout(perfTab);
    perfView_ = new PerfView(perfTab);
    perfLayout->addWidget(perfView_);
    tabs_->addTab(perfTab, "Performance");

    // --- Status bar metrics + platform hint ---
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

    // --- Search filter wiring (escape → literal, case-insensitive) ---
    connect(search_, &QLineEdit::textChanged, this, [this](const QString &text)
            { proxy_->setFilterRegularExpression(
                  QRegularExpression(QRegularExpression::escape(text),
                                     QRegularExpression::CaseInsensitiveOption)); });

    // --- Collector wiring ---
    collector_ = new Collector(this);
    connect(collector_, &Collector::metricsReady, this, &MainWindow::onMetricsReady);
    connect(collector_, &Collector::processesReady, this, &MainWindow::onProcessesReady);
    // feed the overview
    connect(collector_, &Collector::metricsReady, perfView_, &PerfView::onMetrics);

    collector_->start(1000);

    // Default sort: by CPU% desc (adjust column index if needed)
    table_->sortByColumn(1, Qt::DescendingOrder);
}

void MainWindow::onMetricsReady(const SystemMetrics &m)
{
    cpuLabel_->setText(QString("CPU: %1 %").arg(QString::number(m.cpuPercent, 'f', 1)));
    const QString used = QString::number(m.memUsed / (1024.0 * 1024.0), 'f', 1) + " MiB";
    const QString tot = QString::number(m.memTotal / (1024.0 * 1024.0), 'f', 1) + " MiB";
    memLabel_->setText(QString("Mem: %1 / %2").arg(used, tot));

    if (cpuView_)
        cpuView_->updateFrom(m);
    if (memView_)
        memView_->updateFrom(m);
    if (diskView_)
        diskView_->updateFrom(m);
    if (netView_)
        netView_->updateFrom(m);

    // PerfView consumes metrics via its own connection; no manual append here.
}

void MainWindow::onProcessesReady(const QVector<ProcessInfo> &list)
{
    model_->setProcesses(list);
}

qint64 MainWindow::selectedPid() const
{
    const auto sel = table_->selectionModel()->selectedRows();
    if (sel.isEmpty())
        return -1;

    const QModelIndex proxyIdx = sel.first();
    const QModelIndex srcIdx = proxy_->mapToSource(proxyIdx);
    if (!srcIdx.isValid())
        return -1;

    const QModelIndex pidIdx = srcIdx.sibling(srcIdx.row(), 0); // PID in column 0
    bool ok = false;
    qint64 pid = model_->data(pidIdx, Qt::UserRole).toLongLong(&ok);
    if (!ok)
        pid = model_->data(pidIdx, Qt::DisplayRole).toLongLong(&ok);
    return ok ? pid : -1;
}

void MainWindow::onTableContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    QAction *terminate = menu.addAction("Terminate Process");
    connect(terminate, &QAction::triggered, this, &MainWindow::onTerminateSelected);
    menu.exec(table_->viewport()->mapToGlobal(pos));
}

void MainWindow::onTerminateSelected()
{
    const qint64 pid = selectedPid();
    if (pid < 0)
        return;

    const auto ret = QMessageBox::question(
        this, "Confirm Termination",
        QString("Send SIGTERM to PID %1? (Graceful attempt)").arg(pid),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;

    // Graceful first; escalates to force after 1.5s if still alive
    collector_->terminateWithTimeout(pid, 1500);
}
