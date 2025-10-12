#pragma once
#include <QMainWindow>
#include <QVector>
#include <QtCore/qobjectdefs.h>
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

#include "platform_adapter.h" // for SystemMetrics, ProcessInfo
#include "process_model.h"    // ProcessModel
#include "perf_view.h"        // PerfView
#include "collector.h"        // Collector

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

private:
    qint64 selectedPid() const;

    QTabWidget *tabs_{};
    QWidget *processesTab_{};
    QLineEdit *search_{};
    QTableView *table_{};
    QLabel *cpuLabel_{};
    QLabel *memLabel_{};
    QLabel *procCount_{};
    QLabel *topCpu_{};
    QLabel *topMem_{};

    ProcessModel *model_{};
    QSortFilterProxyModel *proxy_{};
    PerfView *perfView_{};
    Collector *collector_{};
    CpuView *cpuView_{};
    MemView *memView_{};
    DiskView *diskView_{};
    NetView *netView_{};
    QSortFilterProxyModel *appsProxy_{}, *bgProxy_{};
    QTableView *appsTable_{}, *bgTable_{};
    QLabel *aggCpuLabel_{}, *aggMemLabel_{}, *aggDiskLabel_{}, *aggNetLabel_{};
};
