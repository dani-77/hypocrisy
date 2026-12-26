#pragma once

#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// CPU and memory use in percent, sampled from /proc, or with sysctl on
// FreeBSD. -1 while unknown.
class SystemStats : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int cpu READ cpu NOTIFY cpuChanged)
    Q_PROPERTY(int memory READ memory NOTIFY memoryChanged)
    Q_PROPERTY(int cores READ cores CONSTANT)
    // In GiB.
    Q_PROPERTY(double memoryUsed READ memoryUsed NOTIFY memorySizeChanged)
    Q_PROPERTY(double memoryTotal READ memoryTotal NOTIFY memorySizeChanged)
    // Only updated by refreshDetails(). -1 when unknown.
    Q_PROPERTY(int temperature READ temperature NOTIFY detailsChanged)
    Q_PROPERTY(int disk READ disk NOTIFY detailsChanged)

public:
    explicit SystemStats(QObject *parent = nullptr);

    int cpu() const { return m_cpu; }
    int memory() const { return m_memory; }
    int cores() const;
    double memoryUsed() const { return m_memoryUsed; }
    double memoryTotal() const { return m_memoryTotal; }
    // CPU temperature in degrees Celsius.
    int temperature() const { return m_temperature; }
    // Use of the root file system in percent, like df.
    int disk() const { return m_disk; }

    Q_INVOKABLE void refreshDetails();

signals:
    void cpuChanged();
    void memoryChanged();
    void memorySizeChanged();
    void detailsChanged();

private:
    void sample();
    void sampleCpu();
    void sampleMemory();
    void updateCpu(qint64 idle, qint64 total);
    // In KiB.
    void updateMemory(qint64 total, qint64 available);

    QTimer m_timer;
    int m_cpu = -1;
    int m_memory = -1;
    double m_memoryUsed = 0;
    double m_memoryTotal = 0;
#ifndef __FreeBSD__
    QString m_temperatureFile;
#endif
    int m_temperature = -1;
    int m_disk = -1;
    qint64 m_previousIdle = -1;
    qint64 m_previousTotal = -1;
};
