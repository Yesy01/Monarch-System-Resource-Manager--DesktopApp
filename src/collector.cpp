#include "collector.h"
#include <QTimer>


Collector::Collector(QObject* parent) : QObject(parent) {
    connect(&timer_, &QTimer::timeout, this, &Collector::tick);
}

void Collector::start(int intervalMs) {
    timer_.start(intervalMs);
}

bool Collector::terminateProcess(qint64 pid, bool force) {   // <-- added
    return adapter_.terminateProcess(pid, force);
}

void Collector::tick() {
    auto m = adapter_.pollMetrics();
    emit metricsReady(m);
    logger_.appendCsv(m);

    auto procs = adapter_.listProcesses();
    emit processesReady(procs);
}

void Collector::terminateWithTimeout(qint64 pid, int timeoutMs) {
    pendingPid_ = -1;

    // Step 1: send SIGTERM
    if (!adapter_.terminateProcess(pid, /*force=*/false)) {
        return; // failed immediately (no permissions or already gone)
    }

    // Step 2: set up an escalation check
    pendingPid_ = pid;
    QTimer::singleShot(timeoutMs, this, &Collector::onEscalateKill);
}

void Collector::onEscalateKill() {
    if (pendingPid_ < 0) return;
    const qint64 pid = pendingPid_;
    pendingPid_ = -1;

    // If it still exists, escalate to SIGKILL
    if (adapter_.processExists(pid)) {
        adapter_.terminateProcess(pid, /*force=*/true);
    }
}
