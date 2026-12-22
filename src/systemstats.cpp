#include "systemstats.h"

#include <QFile>

#include <algorithm>

using namespace std::chrono_literals;

SystemStats::SystemStats(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &SystemStats::sample);
    m_timer.start(2s);
    sample();
}

void SystemStats::sample()
{
    sampleCpu();
    sampleMemory();
}

void SystemStats::sampleCpu()
{
    QFile file(QStringLiteral("/proc/stat"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    // cpu user nice system idle iowait irq softirq steal ...
    const QList<QByteArray> fields = file.readLine().simplified().split(' ');
    if (fields.size() < 9)
        return;
    qint64 total = 0;
    for (int i = 1; i <= 8; ++i)
        total += fields[i].toLongLong();
    const qint64 idle = fields[4].toLongLong() + fields[5].toLongLong();

    const qint64 elapsed = total - m_previousTotal;
    if (m_previousTotal >= 0 && elapsed > 0) {
        const double busy = 1.0 - double(idle - m_previousIdle) / double(elapsed);
        const int cpu = qRound(100 * std::clamp(busy, 0.0, 1.0));
        if (cpu != m_cpu) {
            m_cpu = cpu;
            emit cpuChanged();
        }
    }
    m_previousIdle = idle;
    m_previousTotal = total;
}

void SystemStats::sampleMemory()
{
    QFile file(QStringLiteral("/proc/meminfo"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    qint64 total = 0;
    qint64 available = -1;
    // Files in /proc report size 0, so read them whole instead of using atEnd().
    const QList<QByteArray> lines = file.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("MemTotal:"))
            total = line.simplified().split(' ').value(1).toLongLong();
        else if (line.startsWith("MemAvailable:"))
            available = line.simplified().split(' ').value(1).toLongLong();
    }
    if (total <= 0 || available < 0)
        return;
    const int memory = qRound(100 * (1.0 - double(available) / double(total)));
    if (memory != m_memory) {
        m_memory = memory;
        emit memoryChanged();
    }
}
