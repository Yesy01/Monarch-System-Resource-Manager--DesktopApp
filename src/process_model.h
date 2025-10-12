#pragma once
#include <QAbstractTableModel>
#include <QVector>
#include "platform_adapter.h"

class ProcessModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    // Columns used by MainWindow
    enum Col
    {
        Name = 0,
        PID,
        Cpu,
        Mem,
        Disk,
        Net,
        State,
        COUNT
    };

    // Roles used by proxies/sorting
    enum Roles
    {
        SortRole = Qt::UserRole,
        IsAppRole = Qt::UserRole + 1
    };

    explicit ProcessModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;

    int columnCount(const QModelIndex &parent = {}) const override
    {
        Q_UNUSED(parent);
        return static_cast<int>(COUNT);
    }
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

// protected:
    QHash<int, QByteArray> roleNames() const override;
    void setProcesses(const QVector<ProcessInfo> &list);

private:
    QVector<ProcessInfo> rows_;
};
