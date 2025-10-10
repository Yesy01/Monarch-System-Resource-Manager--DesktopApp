#include "process_model.h"

ProcessModel::ProcessModel(QObject* parent) : QAbstractTableModel(parent) {}

int ProcessModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : rows_.size();
}

QVariant ProcessModel::data(const QModelIndex& idx, int role) const {
    if (!idx.isValid() || idx.row() >= rows_.size()) return {};
    const auto& p = rows_[idx.row()];
    if (role == Qt::DisplayRole) {
        switch (idx.column()) {
        case 0: return p.pid;
        case 1: return p.name;
        case 2: return QString::number(p.cpuPercent, 'f', 1);
        case 3: return QString::number(p.memoryBytes / (1024.0*1024.0), 'f', 1); // MiB
        }
    }
    if (role == Qt::TextAlignmentRole) return Qt::AlignLeft;
    if (role == Qt::UserRole) { // numeric for proxy sorting if needed
        switch (idx.column()) {
        case 0: return p.pid;
        case 2: return p.cpuPercent;
        case 3: return static_cast<double>(p.memoryBytes);
        }
    }
    return {};
}

QVariant ProcessModel::headerData(int section, Qt::Orientation o, int role) const {
    if (o != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
    case 0: return "PID";
    case 1: return "Name";
    case 2: return "CPU %";
    case 3: return "Mem (MiB)";
    }
    return {};
}

void ProcessModel::setProcesses(const QVector<ProcessInfo>& list) {
    beginResetModel();
    rows_ = list;
    endResetModel();
}
