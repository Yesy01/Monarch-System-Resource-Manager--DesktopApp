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
#include <QSettings>
#include <QMenuBar>
#include <QInputDialog>
#include <QActionGroup>
#include <QApplication>
#include <QStyleFactory>
#include <QSignalBlocker>
#include <QColor>
#include <QStringList>
#include <utility>

#include <QtCharts/QAreaSeries>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include "format.h"
#include "chart_utils.h"

#ifdef QT_CHARTS_USE_NAMESPACE
QT_CHARTS_USE_NAMESPACE
#endif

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

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Monarch - System Resource Monitor");

    // 1) Core objects FIRST (avoid nullptr in connect)
    collector_ = new Collector(this);

    QSettings settings;
    currentIntervalMs_ = settings.value("ui/refresh_ms", 1000).toInt();
    loggingEnabled_ = settings.value("logging/enabled", true).toBool();
    currentTheme_ = static_cast<Theme>(settings.value("ui/theme", static_cast<int>(Theme::System)).toInt());

    collector_->setInterval(currentIntervalMs_);
    collector_->setLoggingEnabled(loggingEnabled_);

    // 2) Tabs & views
    tabs_ = new QTabWidget(this);
    setCentralWidget(tabs_);

    // CPU tab
    {
        cpuTab_ = new QWidget(this);
        auto *lay = new QVBoxLayout(cpuTab_);
        cpuView_ = new CpuView(cpuTab_);
        lay->addWidget(cpuView_);
    }

    // Memory tab
    {
        memTab_ = new QWidget(this);
        auto *lay = new QVBoxLayout(memTab_);
        memView_ = new MemView(memTab_);
        lay->addWidget(memView_);
    }

    // Disk tab
    {
        diskTab_ = new QWidget(this);
        auto *lay = new QVBoxLayout(diskTab_);
        diskView_ = new DiskView(diskTab_);
        lay->addWidget(diskView_);
    }

    // Network tab
    {
        netTab_ = new QWidget(this);
        auto *lay = new QVBoxLayout(netTab_);
        netView_ = new NetView(netTab_);
        lay->addWidget(netView_);
    }

    // Processes tab
    processesTab_ = new QWidget(this);
    {
        auto *pv = new QVBoxLayout(processesTab_);

        // Aggregate bar
        aggCpuLabel_ = new QLabel("CPU: --", processesTab_);
        aggMemLabel_ = new QLabel("Mem: -- / --", processesTab_);
        aggDiskLabel_ = new QLabel("Disk: --", processesTab_);
        aggNetLabel_ = new QLabel("Net: --", processesTab_);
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

        searchProxy_ = new QSortFilterProxyModel(this);
        searchProxy_->setSourceModel(model_);
        searchProxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
        searchProxy_->setFilterKeyColumn(-1);
        searchProxy_->setSortRole(ProcessModel::SortRole);

        appsProxy_ = new QSortFilterProxyModel(this);
        appsProxy_->setSourceModel(searchProxy_);
        appsProxy_->setFilterRole(ProcessModel::IsAppRole);
        appsProxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
        appsProxy_->setFilterRegularExpression(QRegularExpression(QStringLiteral("^true$"), QRegularExpression::CaseInsensitiveOption));
        appsProxy_->setSortRole(ProcessModel::SortRole);

        bgProxy_ = new QSortFilterProxyModel(this);
        bgProxy_->setSourceModel(searchProxy_);
        bgProxy_->setFilterRole(ProcessModel::IsAppRole);
        bgProxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
        bgProxy_->setFilterRegularExpression(QRegularExpression(QStringLiteral("^false$"), QRegularExpression::CaseInsensitiveOption));
        bgProxy_->setSortRole(ProcessModel::SortRole);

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
            tv->setColumnWidth(ProcessModel::DiskRead, 110);
            tv->setColumnWidth(ProcessModel::DiskWrite, 110);
            tv->setColumnWidth(ProcessModel::Net, 120);

            // right-align numeric columns
            auto *num = new RightAlignDelegate(tv);
            tv->setItemDelegateForColumn(ProcessModel::PID,  num);
            tv->setItemDelegateForColumn(ProcessModel::Cpu,  num);
            tv->setItemDelegateForColumn(ProcessModel::Mem,       num);
            tv->setItemDelegateForColumn(ProcessModel::DiskRead,  num);
            tv->setItemDelegateForColumn(ProcessModel::DiskWrite, num);
            tv->setItemDelegateForColumn(ProcessModel::Net,       num);

            connect(tv, &QTableView::customContextMenuRequested,
                    this, &MainWindow::onTableContextMenu);

            return tv;
        };

        roleTabs_ = new QTabWidget(processesTab_);
        appsTable_ = makeTable(appsProxy_);
        bgTable_   = makeTable(bgProxy_);

        roleTabs_->addTab(appsTable_, "Applications");
        roleTabs_->addTab(bgTable_, "Background");

        pv->addWidget(roleTabs_);

        // restore last-selected tab
        const int savedIndex = settings.value("ui/procSubTab", 0).toInt();
        roleTabs_->setCurrentIndex(qBound(0, savedIndex, roleTabs_->count() - 1));
        connect(roleTabs_, &QTabWidget::currentChanged, this, [](int idx){
            QSettings().setValue("ui/procSubTab", idx);
        });
    }
    {
        perfTab_ = new QWidget(this);
        auto *perfLayout = new QVBoxLayout(perfTab_);
        perfView_ = new PerfView(perfTab_);
        perfLayout->addWidget(perfView_);
    }

    tabs_->clear();
    tabs_->addTab(processesTab_, tr("Processes"));
    tabs_->addTab(perfTab_,      tr("Performance"));
    tabs_->addTab(cpuTab_,       tr("CPU"));
    tabs_->addTab(memTab_,       tr("Memory"));
    tabs_->addTab(diskTab_,      tr("Disk"));
    tabs_->addTab(netTab_,       tr("Network"));

    allChartViews_.clear();
    if (cpuView_)  allChartViews_.append(cpuView_->chartView());
    if (memView_)  allChartViews_.append(memView_->chartView());
    if (diskView_) allChartViews_.append(diskView_->chartView());
    if (netView_)  allChartViews_.append(netView_->chartView());
    if (perfView_) perfView_->forEachChartView([&](QChartView* view){ if (view) allChartViews_.append(view); });

    const int lastTab = settings.value("ui/lastMainTab", 0).toInt();
    tabs_->setCurrentIndex(qBound(0, lastTab, tabs_->count() - 1));
    connect(tabs_, &QTabWidget::currentChanged, this, [](int idx){
        QSettings().setValue("ui/lastMainTab", idx);
    });

    buildMenus();

    // 3) Wire signals AFTER objects exist
    connect(collector_, &Collector::metricsReady, this, &MainWindow::onMetricsReady);
    connect(collector_, &Collector::processesReady, this, &MainWindow::onProcessesReady);
    connect(collector_, &Collector::metricsReady, perfView_, &PerfView::onMetrics);

    // Aggregate labels live update
    connect(collector_, &Collector::metricsReady, this, [this](const SystemMetrics &m) {
        aggCpuLabel_->setText(QString("CPU: %1").arg(fmtPercent(m.cpuPercent)));
        aggMemLabel_->setText(QString("Mem: %1 / %2")
                                  .arg(fmtMiB(m.memUsed))
                                  .arg(fmtMiB(m.memTotal)));
        aggDiskLabel_->setText(QString("Disk: %1").arg(fmtKBps(m.diskKBps)));
        aggNetLabel_->setText(QString("Net: %1").arg(fmtKBps(m.netKBps)));
    });

    // Search drives both proxies
    connect(search_, &QLineEdit::textChanged, this, [this](const QString &t){
        const QRegularExpression rx(QRegularExpression::escape(t),
                                    QRegularExpression::CaseInsensitiveOption);
        searchProxy_->setFilterRegularExpression(rx);
    });

    // PerfView active only when visible
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int idx){
        const bool on = (tabs_->tabText(idx) == "Performance");
        if (perfView_) perfView_->setActive(on);
    });
    if (perfView_) // initial state
        perfView_->setActive(tabs_->tabText(tabs_->currentIndex()) == "Performance");

    cpuLabel_ = new QLabel("CPU: --", this);
    memLabel_ = new QLabel("Mem: -- / --", this);
    if (statusBar()) {
        statusBar()->addPermanentWidget(cpuLabel_);
        statusBar()->addPermanentWidget(memLabel_);
        statusBar()->hide();
    }

    // Start sampling
    collector_->start(currentIntervalMs_);

    // Optional: default sort by CPU desc on both tables
    appsTable_->sortByColumn(ProcessModel::Cpu, Qt::DescendingOrder);
    bgTable_->sortByColumn(ProcessModel::Cpu, Qt::DescendingOrder);

    // Process termination actions
    auto *actQuit = new QAction(tr("Quit Process"), this);
    actQuit->setShortcut(QKeySequence::Delete);
    addAction(actQuit);
    connect(actQuit, &QAction::triggered, this, [this]{ onTerminate(false); });

    auto *actForceQuit = new QAction(tr("Force Quit Process"), this);
    actForceQuit->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Delete));
    addAction(actForceQuit);
    connect(actForceQuit, &QAction::triggered, this, [this]{ onTerminate(true); });

    // Refresh shortcut
    auto *refreshShortcut = new QShortcut(QKeySequence(Qt::Key_R), this);
    connect(refreshShortcut, &QShortcut::activated, this, [this]{
        if (model_) model_->bypassNextSmoothing();
        if (collector_) collector_->requestImmediateSample();
    });
}

void MainWindow::onMetricsReady(const SystemMetrics &m)
{
    cpuLabel_->setText(QString("CPU: %1").arg(fmtPercent(m.cpuPercent)));
    memLabel_->setText(QString("Mem: %1 / %2").arg(fmtMiB(m.memUsed), fmtMiB(m.memTotal)));

    if (cpuView_)  cpuView_->updateFrom(m);
    if (memView_)  memView_->updateFrom(m);
    if (diskView_) diskView_->updateFrom(m);
    if (netView_)  netView_->updateFrom(m);
}

void MainWindow::onProcessesReady(const QVector<ProcessInfo> &list)
{
    model_->setProcesses(list);
}

void MainWindow::onTerminate(bool force)
{
    auto resolveView = [this]() -> QTableView* {
        QWidget* fw = QApplication::focusWidget();
        while (fw && !qobject_cast<QTableView*>(fw))
            fw = fw->parentWidget();
        if (auto* focused = qobject_cast<QTableView*>(fw)) {
            if (focused == appsTable_ || focused == bgTable_)
                return focused;
        }
        if (appsTable_ && appsTable_->selectionModel() && !appsTable_->selectionModel()->selectedRows().isEmpty())
            return appsTable_;
        if (bgTable_ && bgTable_->selectionModel() && !bgTable_->selectionModel()->selectedRows().isEmpty())
            return bgTable_;
        return appsTable_ ? appsTable_ : bgTable_;
    };

    QTableView* view = resolveView();
    if (!view || !view->selectionModel()) {
        QMessageBox::information(this, tr("No selection"),
                                 tr("Select one or more processes, then press Delete."));
        return;
    }

    QModelIndexList selected = view->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        const QModelIndex currentSel = view->selectionModel()->currentIndex();
        if (currentSel.isValid())
            selected << currentSel;
        else if (view->currentIndex().isValid())
            selected << view->currentIndex();
    }
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("No selection"),
                                 tr("Select one or more processes, then press Delete."));
        return;
    }

    QVector<qint64> pids;
    pids.reserve(selected.size());
    ProcessModel* processModel = nullptr;

    for (const QModelIndex& idx : selected) {
        QModelIndex mapped = idx;
        QAbstractItemModel* current = view->model();
        while (auto* proxy = qobject_cast<QSortFilterProxyModel*>(current)) {
            mapped = proxy->mapToSource(mapped);
            current = proxy->sourceModel();
        }
        processModel = qobject_cast<ProcessModel*>(current);
        if (!processModel)
            continue;
        qint64 pid = processModel->data(mapped, ProcessModel::PidRole).toLongLong();
        if (!pid) {
            QModelIndex pidIdx = processModel->index(mapped.row(), ProcessModel::PID);
            pid = processModel->data(pidIdx, Qt::DisplayRole).toLongLong();
        }
        if (pid)
            pids.append(pid);
    }

    if (!processModel || pids.isEmpty()) {
        QMessageBox::warning(this, tr("No PID"),
                             tr("Could not determine PID(s) from the selection."));
        return;
    }

    if (force) {
        const auto answer = QMessageBox::question(this, tr("Force Quit"),
                            tr("Force quit %1 process(es)? This may cause data loss.").arg(pids.size()));
        if (answer != QMessageBox::Yes)
            return;
    }

    QStringList failures;
    int successCount = 0;
    for (qint64 pid : std::as_const(pids)) {
        if (!collector_ || !collector_->terminateProcess(pid, force)) {
            const QString err = collector_ ? collector_->lastError() : QString();
            failures << tr("PID %1: %2").arg(pid).arg(err.isEmpty() ? tr("Unknown error") : err);
        } else {
            ++successCount;
        }
    }

    if (successCount > 0) {
        if (model_) model_->bypassNextSmoothing();
        if (collector_) collector_->requestImmediateSample();
        QMessageBox::information(this, tr("Terminate sent"),
                                 tr("Sent signal to %1 process(es).").arg(successCount));
    }

    if (!failures.isEmpty()) {
        QMessageBox::warning(this, tr("Terminate failed"),
                             failures.join('\n'));
    }
}

void MainWindow::onTableContextMenu(const QPoint &pos)
{
    // Determine which table sent the signal
    const auto *tv = qobject_cast<QTableView*>(sender());
    if (!tv) return;

    QMenu menu(this);
    QAction *terminate = menu.addAction(tr("Quit Process"));
    connect(terminate, &QAction::triggered, this, [this]{ onTerminate(false); });
    QAction *forceQuit = menu.addAction(tr("Force Quit Process"));
    connect(forceQuit, &QAction::triggered, this, [this]{ onTerminate(true); });
    menu.exec(tv->viewport()->mapToGlobal(pos));
}

void MainWindow::buildMenus()
{
    auto *viewMenu = menuBar()->addMenu(tr("&View"));

    refreshIntervalAction_ = viewMenu->addAction(tr("Set Refresh Interval…"));
    connect(refreshIntervalAction_, &QAction::triggered, this, &MainWindow::changeRefreshInterval);

    loggingAction_ = viewMenu->addAction(tr("Enable Logging"));
    loggingAction_->setCheckable(true);
    connect(loggingAction_, &QAction::toggled, this, [this](bool on) {
        loggingEnabled_ = on;
        collector_->setLoggingEnabled(on);
        QSettings().setValue("logging/enabled", on);
        if (statusBar())
            statusBar()->showMessage(on ? tr("Logging enabled") : tr("Logging disabled"), 2000);
    });
    if (loggingAction_)
    {
        QSignalBlocker block(loggingAction_);
        loggingAction_->setChecked(loggingEnabled_);
    }

    buildThemeMenu(viewMenu);
}

void MainWindow::buildThemeMenu(QMenu *viewMenu)
{
    if (!viewMenu)
        return;

    auto *themeMenu = viewMenu->addMenu(tr("Theme"));
    themeGroup_ = new QActionGroup(this);
    themeGroup_->setExclusive(true);

    themeSystemAction_ = themeMenu->addAction(tr("System"));
    themeSystemAction_->setCheckable(true);
    themeGroup_->addAction(themeSystemAction_);

    themeLightAction_ = themeMenu->addAction(tr("Light"));
    themeLightAction_->setCheckable(true);
    themeGroup_->addAction(themeLightAction_);

    themeDarkAction_ = themeMenu->addAction(tr("Dark"));
    themeDarkAction_->setCheckable(true);
    themeGroup_->addAction(themeDarkAction_);

    connect(themeSystemAction_, &QAction::triggered, this, [this] {
        selectThemeAction(Theme::System);
        applyTheme(Theme::System, true);
    });
    connect(themeLightAction_, &QAction::triggered, this, [this] {
        selectThemeAction(Theme::Light);
        applyTheme(Theme::Light, true);
    });
    connect(themeDarkAction_, &QAction::triggered, this, [this] {
        selectThemeAction(Theme::Dark);
        applyTheme(Theme::Dark, true);
    });

    selectThemeAction(currentTheme_);
    applyTheme(currentTheme_, false);
}

void MainWindow::changeRefreshInterval()
{
    bool ok = false;
    const int ms = QInputDialog::getInt(this, tr("Refresh Interval"),
                                        tr("Milliseconds:"),
                                        currentIntervalMs_, 200, 5000, 50, &ok);
    if (!ok) return;
    currentIntervalMs_ = ms;
    collector_->setInterval(ms);
    QSettings().setValue("ui/refresh_ms", ms);
    collector_->refreshNow();
    if (statusBar())
        statusBar()->showMessage(QString("Refresh interval set to %1 ms").arg(ms), 2000);
}

void MainWindow::selectThemeAction(Theme t)
{
    if (!themeGroup_) return;
    if (themeSystemAction_) themeSystemAction_->setChecked(t == Theme::System);
    if (themeLightAction_)  themeLightAction_->setChecked(t == Theme::Light);
    if (themeDarkAction_)   themeDarkAction_->setChecked(t == Theme::Dark);
}

void MainWindow::applyTheme(Theme t, bool persist)
{
    currentTheme_ = t;

    QPalette paletteToApply;
    if (t == Theme::Dark) {
        paletteToApply.setColor(QPalette::Window, QColor(QStringLiteral("#202124")));
        paletteToApply.setColor(QPalette::Base,   QColor(QStringLiteral("#2a2b2e")));
        paletteToApply.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#303135")));
        paletteToApply.setColor(QPalette::Text,   QColor(QStringLiteral("#e8eaed")));
        paletteToApply.setColor(QPalette::ButtonText, QColor(QStringLiteral("#e8eaed")));
        paletteToApply.setColor(QPalette::WindowText, QColor(QStringLiteral("#e8eaed")));
        paletteToApply.setColor(QPalette::Highlight,  QColor(QStringLiteral("#8ab4f8")));
        paletteToApply.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#202124")));
    } else if (t == Theme::Light) {
        paletteToApply.setColor(QPalette::Window, QColor(QStringLiteral("#f7f7f7")));
        paletteToApply.setColor(QPalette::Base,   QColor(QStringLiteral("#ffffff")));
        paletteToApply.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#f0f0f0")));
        paletteToApply.setColor(QPalette::Text,   QColor(QStringLiteral("#202124")));
        paletteToApply.setColor(QPalette::ButtonText, QColor(QStringLiteral("#202124")));
        paletteToApply.setColor(QPalette::WindowText, QColor(QStringLiteral("#202124")));
        paletteToApply.setColor(QPalette::Highlight,  QColor(QStringLiteral("#1a73e8")));
        paletteToApply.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));
    } else { // System
        paletteToApply = QPalette();
    }
    qApp->setPalette(paletteToApply);

    const bool dark = (t == Theme::Dark);
    const QPalette pal = this->palette();

    auto recolor = [&](QChartView* view) {
        if (!view)
            return;
        auto* chart = view->chart();
        if (!chart)
            return;

        for (auto* series : chart->series()) {
            if (auto* area = qobject_cast<QAreaSeries*>(series)) {
                auto* upper = qobject_cast<QLineSeries*>(area->upperSeries());
                ChartsUtil::recolorSeries(upper, area, pal, dark);
            } else if (auto* line = qobject_cast<QLineSeries*>(series)) {
                ChartsUtil::recolorSeries(line, nullptr, pal, dark);
            }
        }

        const auto* axisX = ChartsUtil::firstAxis(chart, Qt::Horizontal);
        const auto* axisY = ChartsUtil::firstAxis(chart, Qt::Vertical);
        ChartsUtil::applyAxes(chart,
                              axisX ? axisX->titleText() : QString(),
                              axisY ? axisY->titleText() : QString(),
                              dark);
    };

    for (auto* view : allChartViews_)
        recolor(view);

    if (persist)
        QSettings().setValue("ui/theme", static_cast<int>(t));
}
