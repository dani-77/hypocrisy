#include "processes.h"

#include <QDir>
#include <QFile>

#include <algorithm>
#include <chrono>

#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
constexpr qsizetype Shown = 12;

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

qint64 now()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}
}

Processes::Processes(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &Processes::sample);
}

void Processes::setRunning(bool running)
{
    if (running == m_timer.isActive())
        return;
    if (running) {
        m_previousTicks.clear();
        m_previousTime = 0;
        // CPU use needs two samples: take the second one soon.
        m_timer.start(500ms);
        sample();
    } else {
        m_timer.stop();
    }
    emit runningChanged();
}

void Processes::setByMemory(bool byMemory)
{
    if (byMemory == m_byMemory)
        return;
    m_byMemory = byMemory;
    emit byMemoryChanged();
    sort();
}

void Processes::sample()
{
    static const double ticksPerSecond = double(::sysconf(_SC_CLK_TCK));
    static const double memoryPages = double(::sysconf(_SC_PHYS_PAGES));

    const qint64 time = now();
    const double seconds = m_previousTime > 0 ? double(time - m_previousTime) / 1000 : 0;
    if (seconds > 0)
        m_timer.setInterval(2s);

    m_processes.clear();
    QHash<int, qint64> ticks;
    const QStringList entries = QDir(u"/proc"_s).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Unsorted);
    for (const QString &entry : entries) {
        bool ok = false;
        const int pid = entry.toInt(&ok);
        if (!ok)
            continue;
        // pid (name) state ppid ...: the name can hold spaces and parentheses.
        const QByteArray stat = readAll("/proc/"_L1 + entry + "/stat"_L1);
        const qsizetype open = stat.indexOf('(');
        const qsizetype close = stat.lastIndexOf(')');
        if (open < 0 || close < open)
            continue; // It has just ended.
        // From the state on: utime and stime are 11 and 12, the resident pages 21.
        const QList<QByteArray> fields = stat.sliced(close + 1).simplified().split(' ');
        if (fields.size() < 22)
            continue;
        Process process{pid, QString::fromUtf8(stat.sliced(open + 1, close - open - 1)),
                        fields[11].toLongLong() + fields[12].toLongLong(), 0, 0};
        const auto previous = m_previousTicks.constFind(pid);
        if (seconds > 0 && previous != m_previousTicks.constEnd())
            process.cpu = std::max(0.0, 100 * double(process.ticks - *previous) / ticksPerSecond / seconds);
        process.memory = 100 * fields[21].toDouble() / memoryPages;
        ticks.insert(pid, process.ticks);
        m_processes << process;
    }
    m_previousTicks = ticks;
    m_previousTime = time;
    sort();
}

void Processes::sort()
{
    const auto end = m_processes.begin() + std::min(Shown, m_processes.size());
    std::partial_sort(m_processes.begin(), end, m_processes.end(), [this](const Process &a, const Process &b) {
        const double left = m_byMemory ? a.memory : a.cpu;
        const double right = m_byMemory ? b.memory : b.cpu;
        return left != right ? left > right : a.pid < b.pid;
    });
    m_top.clear();
    for (auto process = m_processes.begin(); process != end; ++process) {
        m_top << QVariantMap{{u"pid"_s, process->pid}, {u"name"_s, process->name},
                             {u"cpu"_s, process->cpu}, {u"memory"_s, process->memory}};
    }
    emit topChanged();
}
