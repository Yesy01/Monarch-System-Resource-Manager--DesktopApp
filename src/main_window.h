#pragma once
#include <QMainWindow>
#include <QVector>
#include "collector.h"
#include "process_model.h"

class QTabWidget;
class QTableView;
class QLineEdit;
class QLabel;
class QSortFilterProxyModel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onMetricsReady(const SystemMetrics& m);
    void onProcessesReady(const QVector<ProcessInfo>& list);

    // context menu + actions
    void onTableContextMenu(const QPoint& pos);
    void onTerminateSelected();

private:
    qint64 selectedPid() const;

    Collector* collector_{};
    QTabWidget* tabs_{};

    // Processes tab
    QWidget* processesTab_{};
    QLineEdit* search_{};
    QTableView* table_{};
    ProcessModel* model_{};
    QSortFilterProxyModel* proxy_{};

    // Status
    QLabel* cpuLabel_{};
    QLabel* memLabel_{};
};
