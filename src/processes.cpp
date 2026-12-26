#include "processes.h"

#include <QDir>
#include <QFile>

#include <algorithm>
#include <chrono>

#ifdef __FreeBSD__
#include <sys/types.h>
#include <sys/proc.h>
#include <sys/sysctl.h>
#include <sys/user.h>

#include <cstring>
#include <vector>
#endif
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
constexpr qsizetype Shown = 12;

#ifndef __FreeBSD__
QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
#endif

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

#ifdef __FreeBSD__
// The kernel counts in microseconds.
double Processes::ticksPerSecond()
{
    return 1e6;
}

QList<Processes::Usage> Processes::readUsage()
{
    int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC};
    size_t size = 0;
    if (::sysctl(mib, std::size(mib), nullptr, &size, nullptr, 0) != 0)
        return {};
    // Room for processes started in between.
    std::vector<kinfo_proc> table(size / sizeof(kinfo_proc) + 32);
    size = table.size() * sizeof(kinfo_proc);
    if (::sysctl(mib, std::size(mib), table.data(), &size, nullptr, 0) != 0
        || size < sizeof(kinfo_proc) || table[0].ki_structsize != int(sizeof(kinfo_proc)))
        return {};
    table.resize(size / sizeof(kinfo_proc));

    QList<Usage> result;
    for (const kinfo_proc &process : table) {
        // The time the CPUs do nothing is a kernel process here.
        if ((process.ki_flag & P_SYSTEM) && std::strcmp(process.ki_comm, "idle") == 0)
            continue;
        result << Usage{process.ki_pid, QString::fromUtf8(process.ki_comm), qint64(process.ki_runtime),
                        double(process.ki_rssize)};
    }
    return result;
}
#else
double Processes::ticksPerSecond()
{
    static const double ticks = double(::sysconf(_SC_CLK_TCK));
    return ticks;
}

QList<Processes::Usage> Processes::readUsage()
{
    QList<Usage> result;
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
        result << Usage{pid, QString::fromUtf8(stat.sliced(open + 1, close - open - 1)),
                        fields[11].toLongLong() + fields[12].toLongLong(), fields[21].toDouble()};
    }
    return result;
}
#endif

void Processes::sample()
{
    static const double memoryPages = double(::sysconf(_SC_PHYS_PAGES));

    const qint64 time = now();
    const double seconds = m_previousTime > 0 ? double(time - m_previousTime) / 1000 : 0;
    if (seconds > 0)
        m_timer.setInterval(2s);

    m_processes.clear();
    QHash<int, qint64> ticks;
    for (const Usage &usage : readUsage()) {
        Process process{usage.pid, usage.name, usage.ticks, 0, 0};
        const auto previous = m_previousTicks.constFind(usage.pid);
        if (seconds > 0 && previous != m_previousTicks.constEnd())
            process.cpu = std::max(0.0, 100 * double(process.ticks - *previous) / ticksPerSecond() / seconds);
        process.memory = 100 * usage.pages / memoryPages;
        ticks.insert(usage.pid, process.ticks);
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
