#pragma once
#include <QAbstractTableModel>
#include <QVector>
#include "platform_adapter.h"  



class ProcessModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit ProcessModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override { Q_UNUSED(parent); return 4; }
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation, int role) const override;
    void setProcesses(const QVector<ProcessInfo>& list);
private:
    QVector<ProcessInfo> rows_;
};
