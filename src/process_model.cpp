#include "process_model.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QVariant>

#include "format.h"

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
        return "CPU";
    case Mem:
        return "Memory";
    case Disk:
        return "Disk";
    case Net:
        return "Network";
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
            return fmtPercent(p.cpuPercent);
        case Mem:
            return fmtMiB(p.memBytes);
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
            return QVariant::fromValue(Qt::Alignment(Qt::AlignRight | Qt::AlignVCenter));
    }

    if (role == Qt::ToolTipRole)
    {
        switch (col)
        {
        case Cpu:
            return QStringLiteral("Smoothed CPU usage (EMA)");
        case Mem:
            return QStringLiteral("Resident memory");
        case Disk:
            return QStringLiteral("Disk throughput (KB/s)");
        case Net:
            return QStringLiteral("Network throughput (KB/s)");
        default:
            return {};
        }
    }

    return {};
}

void ProcessModel::setProcesses(const QVector<ProcessInfo> &in)
{
    QVector<ProcessInfo> merged = in;
    QSet<qint64> seen;
    seen.reserve(merged.size());

    for (auto &p : merged)
    {
        const double cpuNow = p.cpuPercent;
        double smooth = cpuNow;
        if (!bypassEmaOnce_)
        {
            const double prev = lastCpu_.value(p.pid, cpuNow);
            smooth = kEmaAlpha_ * prev + (1.0 - kEmaAlpha_) * cpuNow;
        }
        lastCpu_[p.pid] = smooth;
        p.cpuPercent = smooth;
        seen.insert(p.pid);
    }
    bypassEmaOnce_ = false;

    // drop entries for processes that disappeared
    for (auto it = lastCpu_.begin(); it != lastCpu_.end(); )
    {
        if (!seen.contains(it.key()))
            it = lastCpu_.erase(it);
        else
            ++it;
    }

    beginResetModel();
    processes_ = std::move(merged);
    endResetModel();
}

void ProcessModel::bypassNextSmoothing()
{
    bypassEmaOnce_ = true;
}

qint64 ProcessModel::pidAt(int row) const
{
    if (row < 0 || row >= processes_.size())
        return -1;
    return processes_.at(row).pid;
}
