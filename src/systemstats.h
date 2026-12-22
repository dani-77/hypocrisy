#pragma once

#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// CPU and memory use in percent, sampled from /proc. -1 while unknown.
class SystemStats : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int cpu READ cpu NOTIFY cpuChanged)
    Q_PROPERTY(int memory READ memory NOTIFY memoryChanged)

public:
    explicit SystemStats(QObject *parent = nullptr);

    int cpu() const { return m_cpu; }
    int memory() const { return m_memory; }

signals:
    void cpuChanged();
    void memoryChanged();

private:
    void sample();
    void sampleCpu();
    void sampleMemory();

    QTimer m_timer;
    int m_cpu = -1;
    int m_memory = -1;
    qint64 m_previousIdle = -1;
    qint64 m_previousTotal = -1;
};
