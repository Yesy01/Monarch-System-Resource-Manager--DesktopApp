#include "process_model.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QVariant>

ProcessModel::ProcessModel(QObject *parent) : QAbstractTableModel(parent) {}

int ProcessModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return processes_.size();
}

int ProcessModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return static_cast<int>(COUNT);
}

QVariant ProcessModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section)
    {
    case Name:
        return "Process";
    case PID:
        return "PID";
    case Cpu:
        return "CPU (%)";
    case Mem:
        return "Memory";
    case Disk:
        return "Disk (KB/s)";
    case Net:
        return "Network (KB/s)";
    case State:
        return "State";
    default:
        return {};
    }
}

Qt::ItemFlags ProcessModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QHash<int, QByteArray> ProcessModel::roleNames() const
{
    QHash<int, QByteArray> r;
    r[SortRole] = "sortRole";
    r[IsAppRole] = "isApp";
    return r;
}

QVariant ProcessModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};

    const auto &p = processes_.at(index.row());
    const int col = index.column();

    // user roles for proxies/sorting
    if (role == IsAppRole)
    {
        return isLikelyApp(p.name);
    }
    if (role == SortRole)
    {
        switch (col)
        {
        case Name:
            return p.name.toLower();
        case PID:
            return QVariant::fromValue<qint64>(p.pid);
        case Cpu:
            return p.cpuPercent;
        case Mem:
            return static_cast<qulonglong>(p.memBytes);
        case Disk:
            return 0.0; // per-process I/O pending
        case Net:
            return 0.0; // per-process I/O pending
        case State:
            return p.state;
        }
        return {};
    }

    // display
    if (role == Qt::DisplayRole)
    {
        switch (col)
        {
        case Name:
            return p.name;
        case PID:
            return QString::number(p.pid);
        case Cpu:
            return QString::number(p.cpuPercent, 'f', 1);
        case Mem:
            return formatMem(p.memBytes);
        case Disk:
            return "—";
        case Net:
            return "—";
        case State:
            return p.state;
        }
    }

    // right align numeric columns
    if (role == Qt::TextAlignmentRole)
    {
        if (col == PID || col == Cpu || col == Mem || col == Disk || col == Net)
            return QVariant::fromValue<int>(int(Qt::AlignRight | Qt::AlignVCenter));
    }

    return {};
}

void ProcessModel::setProcesses(const QVector<ProcessInfo> &in)
{
    // EMA smoothing of per-process CPU% for nicer UX
    QVector<ProcessInfo> merged = in;
    for (auto &p : merged)
    {
        const double old = prevCpu_.value(p.pid, p.cpuPercent);
        const double smooth = 0.6 * old + 0.4 * p.cpuPercent;
        p.cpuPercent = smooth;
        prevCpu_[p.pid] = smooth;
    }

    beginResetModel();
    processes_ = std::move(merged);
    endResetModel();
}
