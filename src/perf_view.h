#pragma once
#include <QWidget>
#include <QVBoxLayout>

// Qt Charts headers
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

class PerfView : public QWidget {
    Q_OBJECT
public:
    explicit PerfView(QWidget* parent=nullptr);

public:
    void appendCpuPoint(double percent);
    void setActive(bool on);

private:
    QChart*      chart_{nullptr};
    QChartView*  view_{nullptr};
    QLineSeries* series_{nullptr};
    QValueAxis*  xAxis_{nullptr};
    QValueAxis*  yAxis_{nullptr};
    int   maxPoints_{120};
    bool  active_{false};
    qint64 x_{0};
};
