#pragma once

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// The processes using the most CPU or memory, sampled while running:
// from /proc, or with sysctl on FreeBSD.
class Processes : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(bool byMemory READ byMemory WRITE setByMemory NOTIFY byMemoryChanged)
    // Each has pid, name, cpu and memory. CPU is in percent of one core, memory
    // in percent of all of it.
    Q_PROPERTY(QVariantList top READ top NOTIFY topChanged)

public:
    explicit Processes(QObject *parent = nullptr);

    bool running() const { return m_timer.isActive(); }
    void setRunning(bool running);
    bool byMemory() const { return m_byMemory; }
    void setByMemory(bool byMemory);
    QVariantList top() const { return m_top; }

signals:
    void runningChanged();
    void byMemoryChanged();
    void topChanged();

private:
    struct Process {
        int pid;
        QString name;
        qint64 ticks;
        double cpu;
        double memory;
    };

    struct Usage {
        int pid;
        QString name;
        // CPU time so far, and the resident memory in pages.
        qint64 ticks;
        double pages;
    };

    static double ticksPerSecond();
    static QList<Usage> readUsage();
    void sample();
    void sort();

    QTimer m_timer;
    bool m_byMemory = false;
    QList<Process> m_processes;
    QVariantList m_top;
    // CPU time of each process in the previous sample, and when it was.
    QHash<int, qint64> m_previousTicks;
    qint64 m_previousTime = 0;
};
