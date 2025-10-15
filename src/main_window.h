#pragma once
#include <QMainWindow>
#include <QVector>
#include <QtCore/qobjectdefs.h>
#include <QAction>
#include <QActionGroup>
#include "cpu_view.h"
#include "mem_view.h"
#include "disk_view.h"
#include "net_view.h"

class QTabWidget;
class QLineEdit;
class QLabel;
class QTableView;
class QSortFilterProxyModel;
class QMenu;
class QAction;
class QActionGroup;
class QChartView;

#include "platform_adapter.h" // for SystemMetrics, ProcessInfo
#include "process_model.h"    // ProcessModel
#include "perf_view.h"        // PerfView
#include "collector.h"        // Collector

enum class Theme { System = 0, Light = 1, Dark = 2 };

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private Q_SLOTS:
    void onMetricsReady(const SystemMetrics &m);
    void onProcessesReady(const QVector<ProcessInfo> &list);
    void onTableContextMenu(const QPoint &pos);
    void onTerminateSelected();
    void changeRefreshInterval();

private:
    qint64 selectedPid() const;
    void applyTheme(Theme t, bool persist = false);
    void selectThemeAction(Theme t);
    void buildMenus();
    void buildThemeMenu(QMenu *viewMenu);
    void terminateSelectedProcess();

    QTabWidget *tabs_{};
    QWidget *processesTab_{};
    QWidget *perfTab_{};
    QWidget *cpuTab_{};
    QWidget *memTab_{};
    QWidget *diskTab_{};
    QWidget *netTab_{};
    QLineEdit *search_{};
    QTableView *table_{};
    QLabel *cpuLabel_{};
    QLabel *memLabel_{};
    QLabel *procCount_{};
    QLabel *topCpu_{};
    QLabel *topMem_{};

    ProcessModel *model_{};
    QSortFilterProxyModel *searchProxy_{};
    PerfView *perfView_{};
    Collector *collector_{};
    CpuView *cpuView_{};
    MemView *memView_{};
    DiskView *diskView_{};
    NetView *netView_{};
    QSortFilterProxyModel *appsProxy_{}, *bgProxy_{};
    QTabWidget *roleTabs_{};
    QTableView *appsTable_{}, *bgTable_{};
    QLabel *aggCpuLabel_{}, *aggMemLabel_{}, *aggDiskLabel_{}, *aggNetLabel_{};

    int currentIntervalMs_{1000};
    bool loggingEnabled_{true};
    Theme currentTheme_{Theme::System};

    QAction *loggingAction_{};
    QAction *refreshIntervalAction_{};
    QAction *themeSystemAction_{};
    QAction *themeLightAction_{};
    QAction *themeDarkAction_{};
    QActionGroup *themeGroup_{};

    QVector<QChartView*> allChartViews_;
};
