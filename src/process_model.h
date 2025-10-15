#pragma once
#include <QtCore/QAbstractTableModel>
#include <QtCore/QVector>
#include <QtCore/QHash>
#include <QtCore/QSet>
#include <QtCore/QPair>
#include "platform_adapter.h"   // for ProcessInfo

class ProcessModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Col { Name=0, PID, Cpu, Mem, DiskRead, DiskWrite, Net, State, COUNT };
    enum Roles { SortRole = Qt::UserRole, IsAppRole = Qt::UserRole + 1 };

    explicit ProcessModel(QObject* parent=nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setProcesses(const QVector<ProcessInfo>& in);
    const QVector<ProcessInfo>& processes() const { return processes_; }
    void bypassNextSmoothing();
    qint64 pidAt(int row) const;

private:
    static bool isLikelyApp(const QString& name) {
        const QString n = name.toLower();
        // crude but effective split
        if (n.endsWith("d")) return false; // daemons: launchservicesd, configd, etc.
        if (n.contains("daemon") || n.contains("agent") || n.contains("helper")) return false;
        return true;
    }

    QVector<ProcessInfo> processes_;
    QHash<qint64, double> lastCpu_;
#if defined(Q_OS_MAC)
    QHash<qint64, QPair<quint64, quint64>> prevIoBytes_;
    QHash<qint64, qint64> prevIoTimeMs_;
#endif
    bool bypassEmaOnce_{false};
    static constexpr double kEmaAlpha_ = 0.6; // previous weight
};
