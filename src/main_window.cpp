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

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Monarch - System Resource Monitor");

    tabs_ = new QTabWidget(this);
    setCentralWidget(tabs_);

    // --- Processes tab (default) ---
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
    proxy_->setFilterKeyColumn(-1);    // all columns
    proxy_->setSortRole(Qt::UserRole); // numeric sorting

    table_ = new QTableView(processesTab_);
    table_->setModel(proxy_);
    table_->setSortingEnabled(true);
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table_, &QWidget::customContextMenuRequested,
            this, &MainWindow::onTableContextMenu);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    vbox->addWidget(table_);

    tabs_->addTab(processesTab_, "Processes");

    // --- Performance tab placeholder ---
    auto *perfTab = new QWidget(this);
    auto *perfLayout = new QVBoxLayout(perfTab);
    auto *placeholder = new QLabel("Performance charts will appear here (deferred).");
    perfLayout->addWidget(placeholder);
    tabs_->addTab(perfTab, "Performance");

    // --- Status bar metrics ---
    cpuLabel_ = new QLabel("CPU: -- %", this);
    memLabel_ = new QLabel("Mem: -- / --", this);
    statusBar()->addPermanentWidget(cpuLabel_);
    statusBar()->addPermanentWidget(memLabel_);

    // --- Wiring search filter ---
    connect(search_, &QLineEdit::textChanged, proxy_, &QSortFilterProxyModel::setFilterFixedString);

    // --- Collector wiring ---
    collector_ = new Collector(this);
    connect(collector_, &Collector::metricsReady, this, &MainWindow::onMetricsReady);
    connect(collector_, &Collector::processesReady, this, &MainWindow::onProcessesReady);
    collector_->start(1000);
}

void MainWindow::onMetricsReady(const SystemMetrics &m)
{
    cpuLabel_->setText(QString("CPU: %1 %").arg(QString::number(m.cpuPercent, 'f', 1)));
    QString used = QString::number(m.memUsed / (1024.0 * 1024.0), 'f', 1) + " MiB";
    QString tot = QString::number(m.memTotal / (1024.0 * 1024.0), 'f', 1) + " MiB";
    memLabel_->setText(QString("Mem: %1 / %2").arg(used, tot));
}

void MainWindow::onProcessesReady(const QVector<ProcessInfo> &list)
{
    model_->setProcesses(list);
}

qint64 MainWindow::selectedPid() const
{
    auto sel = table_->selectionModel()->selectedRows();
    if (sel.isEmpty())
        return -1;
    QModelIndex proxyIdx = sel.first();
    QModelIndex srcIdx = proxy_->mapToSource(proxyIdx);
    if (!srcIdx.isValid())
        return -1;
    QModelIndex pidIdx = srcIdx.sibling(srcIdx.row(), 0);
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
    auto ret = QMessageBox::question(
        this, "Confirm Termination",
        QString("Send SIGTERM to PID %1? (Graceful attempt)").arg(pid),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;

    collector_->terminateWithTimeout(pid, 1500); // 1.5s grace period
    const bool ok = true;                        // we initiated; final outcome depends on OS/permissions

    if (!ok)
    {
        QMessageBox::warning(this, "Terminate Failed",
                             "The process may have already exited or permission was denied.");
    }
}
