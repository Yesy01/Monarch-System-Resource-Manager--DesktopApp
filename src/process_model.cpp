#include "process_model.h"
#include <QAbstractTableModel>


ProcessModel::ProcessModel(QObject *parent) : QAbstractTableModel(parent) {}

int ProcessModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : rows_.size();
}

QVariant ProcessModel::data(const QModelIndex &idx, int role) const
{
    if (!idx.isValid() || idx.row() >= rows_.size())
        return {};
    const auto &p = rows_[idx.row()];
    if (role == IsAppRole)
        return p.isApp;

    if (role == Qt::DisplayRole)
    {
        switch (idx.column())
        {
        case Name:
            return p.name;
        case PID:
            return QString::number(p.pid);
        case Cpu:
            return QString::number(p.cpuPercent, 'f', 1);
        case Mem:
            return QString::number(p.memBytes / (1024.0 * 1024.0), 'f', 1);
        case Disk:
            return QString::number(p.diskKBps, 'f', 1);
        case Net:
            return QString::number(p.netKBps, 'f', 1);
        case State:
            return p.state;
        }
    }
    if (role == SortRole)
    {
        switch (idx.column())
        {
        case Name:
            return p.name;
        case PID:
            return (qlonglong)p.pid;
        case Cpu:
            return p.cpuPercent;
        case Mem:
            return (double)p.memBytes;
        case Disk:
            return p.diskKBps;
        case Net:
            return p.netKBps;
        default:
            return {};
        }
    }
    if (role == Qt::TextAlignmentRole)
        return Qt::AlignLeft;
    if (role == Qt::UserRole)
    { // numeric for proxy sorting if needed
        switch (idx.column())
        {
        case PID:
            return p.pid;
        case Cpu:
            return p.cpuPercent;
        case Mem:
            return static_cast<double>(p.memBytes);
        }
    }
    return {};
}


QVariant ProcessModel::headerData(int s, Qt::Orientation o, int r) const
{
    if (o != Qt::Horizontal || r != Qt::DisplayRole)
        return {};
    switch (s)
    {
    case Name:
        return "Process";
    case PID:
        return "PID";
    case Cpu:
        return "CPU (%)";
    case Mem:
        return "Memory (MiB)";
    case Disk:
        return "Disk (KB/s)";
    case Net:
        return "Network (KB/s)";
    case State:
        return "State";
    }
    return {};
}

void ProcessModel::setProcesses(const QVector<ProcessInfo> &list)
{
    beginResetModel();
    rows_ = list;
    endResetModel();
}
Qt::ItemFlags ProcessModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    // Non-editable table, selectable + enabled.
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QHash<int, QByteArray> ProcessModel::roleNames() const
{
    // Widgets don't strictly need this, but defining it satisfies the vtable
    // and keeps things consistent if you ever expose the model to QML.
    QHash<int, QByteArray> roles = QAbstractTableModel::roleNames();
    roles[Qt::DisplayRole] = "display";
    roles[SortRole]         = "sortRole";  // your custom sort key
    roles[IsAppRole]        = "isApp";     // app vs background
    return roles;
}