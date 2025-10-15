#include "process_model.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QVariant>
#include <QtCore/QDateTime>

#if defined(Q_OS_MAC)
#  include <libproc.h>
#  include <sys/resource.h>
#endif

#include "format.h"

namespace {

static bool readPidDiskIO(int pid, quint64& outRead, quint64& outWrite)
{
#if defined(Q_OS_MAC)
#  if defined(RUSAGE_INFO_CURRENT)
    rusage_info_current ri{};
    if (proc_pid_rusage(pid, RUSAGE_INFO_CURRENT, reinterpret_cast<rusage_info_t*>(&ri)) == 0) {
        outRead  = ri.ri_diskio_bytesread;
        outWrite = ri.ri_diskio_byteswritten;
        return true;
    }
#  endif
#  if defined(RUSAGE_INFO_V2)
    rusage_info_v2 ri2{};
    if (proc_pid_rusage(pid, RUSAGE_INFO_V2, reinterpret_cast<rusage_info_t*>(&ri2)) == 0) {
        outRead  = ri2.ri_diskio_bytesread;
        outWrite = ri2.ri_diskio_byteswritten;
        return true;
    }
#  endif
#endif
    outRead = outWrite = 0;
    return false;
}

} // namespace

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
    case DiskRead:
        return "Disk Read KB/s";
    case DiskWrite:
        return "Disk Write KB/s";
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
    r[PidRole] = "pid";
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
    if (role == PidRole)
    {
        return static_cast<qint64>(p.pid);
    }
    if (role == IsAppRole)
    {
        return p.isApp;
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
        case DiskRead:
            return p.diskReadKBps;
        case DiskWrite:
            return p.diskWriteKBps;
        case Net:
            return p.netKBps;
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
        case DiskRead:
#if defined(Q_OS_MAC)
            return fmtKBps(p.diskReadKBps);
#else
            return QStringLiteral("—");
#endif
        case DiskWrite:
#if defined(Q_OS_MAC)
            return fmtKBps(p.diskWriteKBps);
#else
            return QStringLiteral("—");
#endif
        case Net:
#if defined(Q_OS_MAC)
            return QStringLiteral("—");
#else
            return fmtKBps(p.netKBps);
#endif
        case State:
            return p.state;
        }
    }

    // right align numeric columns
    if (role == Qt::TextAlignmentRole)
    {
        if (col == PID || col == Cpu || col == Mem || col == DiskRead || col == DiskWrite || col == Net)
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
        case DiskRead:
            return QStringLiteral("Disk read throughput (KB/s)");
        case DiskWrite:
            return QStringLiteral("Disk write throughput (KB/s)");
        case Net:
#if defined(Q_OS_MAC)
            return QStringLiteral("Per-process network not available on macOS (MVP)");
#else
            return QStringLiteral("Network throughput (KB/s)");
#endif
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

#if defined(Q_OS_MAC)
        quint64 readBytes = 0;
        quint64 writeBytes = 0;
        p.diskReadKBps = 0.0;
        p.diskWriteKBps = 0.0;
        p.diskKBps = 0.0;
        p.netKBps = 0.0;

        if (readPidDiskIO(static_cast<int>(p.pid), readBytes, writeBytes)) {
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            const auto prev = prevIoBytes_.value(p.pid, qMakePair(readBytes, writeBytes));
            const qint64 prevMs = prevIoTimeMs_.value(p.pid, nowMs);
            const qint64 dtMs = qMax<qint64>(1, nowMs - prevMs);
            const double seconds = dtMs / 1000.0;

            if (seconds > 0.0) {
                if (readBytes >= prev.first)
                    p.diskReadKBps = static_cast<double>(readBytes - prev.first) / 1024.0 / seconds;
                if (writeBytes >= prev.second)
                    p.diskWriteKBps = static_cast<double>(writeBytes - prev.second) / 1024.0 / seconds;
            }
            p.diskKBps = p.diskReadKBps + p.diskWriteKBps;

            prevIoBytes_.insert(p.pid, qMakePair(readBytes, writeBytes));
            prevIoTimeMs_.insert(p.pid, nowMs);
        } else {
            prevIoBytes_.remove(p.pid);
            prevIoTimeMs_.remove(p.pid);
        }
#endif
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
#if defined(Q_OS_MAC)
    for (auto it = prevIoBytes_.begin(); it != prevIoBytes_.end(); )
    {
        if (!seen.contains(it.key()))
            it = prevIoBytes_.erase(it);
        else
            ++it;
    }
    for (auto it = prevIoTimeMs_.begin(); it != prevIoTimeMs_.end(); )
    {
        if (!seen.contains(it.key()))
            it = prevIoTimeMs_.erase(it);
        else
            ++it;
    }
#endif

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
