#include <QtTest/QtTest>
#include <cmath>

struct CpuTicks {
    quint64 user{};
    quint64 sys{};
    quint64 idle{};
};

static double cpuPercent(const CpuTicks& prev, const CpuTicks& cur)
{
    const quint64 dUser = (cur.user >= prev.user) ? (cur.user - prev.user) : 0;
    const quint64 dSys  = (cur.sys  >= prev.sys)  ? (cur.sys  - prev.sys)  : 0;
    const quint64 dIdle = (cur.idle >= prev.idle) ? (cur.idle - prev.idle) : 0;
    const quint64 used  = dUser + dSys;
    const quint64 tot   = used + dIdle;
    if (tot == 0) return 0.0;
    double pct = (static_cast<double>(used) / static_cast<double>(tot)) * 100.0;
    if (pct < 0.0) pct = 0.0;
    if (pct > 100.0) pct = 100.0;
    return pct;
}

static double ema(double previous, double current, double alpha)
{
    return alpha * current + (1.0 - alpha) * previous;
}

class CpuMathTests : public QObject
{
    Q_OBJECT
private slots:
    void cpu_usage_basic();
    void cpu_usage_zero_total();
    void ema_basic();
    void ema_converges_on_constant();
};

void CpuMathTests::cpu_usage_basic()
{
    CpuTicks prev{1000, 500, 2000};
    CpuTicks cur {1020, 510, 2070};
    const double pct = cpuPercent(prev, cur);
    QVERIFY2(std::abs(pct - 30.0) < 1e-6, "Expected ~30% CPU");
}

void CpuMathTests::cpu_usage_zero_total()
{
    CpuTicks prev{100, 100, 100};
    CpuTicks cur {100, 100, 100};
    const double pct = cpuPercent(prev, cur);
    QVERIFY2(std::abs(pct - 0.0) < 1e-9, "Expected 0% when no tick change");
}

void CpuMathTests::ema_basic()
{
    const double alpha = 0.4;
    double prev = 10.0;
    double cur  = 30.0;
    const double out = ema(prev, cur, alpha);
    QVERIFY2(std::abs(out - 18.0) < 1e-9, "EMA basic calculation failed");
}

void CpuMathTests::ema_converges_on_constant()
{
    const double alpha = 0.4;
    double smoothed = 0.0;
    for (int i = 0; i < 20; ++i)
        smoothed = ema(smoothed, 50.0, alpha);
    QVERIFY2(std::abs(smoothed - 50.0) < 1.0, "EMA should converge near constant input");
}

QTEST_APPLESS_MAIN(CpuMathTests)
#include "test_cpu_math.moc"
