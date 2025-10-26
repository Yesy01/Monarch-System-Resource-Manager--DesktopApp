#include <QtTest>

static double ema(double cur, double prev) { return 0.4 * cur + 0.6 * prev; }

class Ema : public QObject {
    Q_OBJECT
private slots:
    void ema_smooths() {
        QCOMPARE(ema(100.0, 0.0), 40.0);
        QCOMPARE(ema(100.0, 40.0), 64.0);
        QVERIFY(ema(10.0, 10.0) == 10.0);
    }
};

QTEST_MAIN(Ema)
#include "test_ema.moc"
