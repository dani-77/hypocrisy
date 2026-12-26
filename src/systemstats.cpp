#include "systemstats.h"

#include <QDir>
#include <QFile>
#include <QStorageInfo>

#include <algorithm>
#include <cmath>

#ifdef __FreeBSD__
#include <sys/types.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#endif
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
constexpr double KiBPerGiB = 1024 * 1024;

#ifdef __FreeBSD__
template <typename T>
bool readSysctl(const char *name, T &value)
{
    size_t size = sizeof value;
    return ::sysctlbyname(name, &value, &size, nullptr, 0) == 0 && size == sizeof value;
}

// From coretemp(4) or amdtemp(4) if loaded, or the first ACPI thermal zone.
int readTemperature()
{
    for (const char *name : {"dev.cpu.0.temperature", "hw.acpi.thermal.tz0.temperature"}) {
        int decikelvins = 0;
        if (readSysctl(name, decikelvins) && decikelvins > 0)
            return qRound((decikelvins - 2731.5) / 10);
    }
    return -1;
}
#else
QByteArray readLine(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readLine().trimmed() : QByteArray();
}

// The sensor for the whole CPU package, or the first thermal zone.
QString findTemperatureFile()
{
    const QDir hwmon(u"/sys/class/hwmon"_s);
    for (const QString &chip : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QDir directory(hwmon.filePath(chip));
        for (const QString &label : directory.entryList({u"temp*_label"_s}, QDir::Files)) {
            const QByteArray name = readLine(directory.filePath(label));
            if (name == "Package id 0" || name == "Tctl" || name == "Tdie")
                return directory.filePath(label.chopped(5) + "input"_L1);
        }
    }
    const QDir thermal(u"/sys/class/thermal"_s);
    for (const QString &zone : thermal.entryList({u"thermal_zone*"_s}, QDir::Dirs)) {
        if (readLine(thermal.filePath(zone + "/type"_L1)) == "x86_pkg_temp")
            return thermal.filePath(zone + "/temp"_L1);
    }
    return thermal.filePath(u"thermal_zone0/temp"_s);
}
#endif
}

SystemStats::SystemStats(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &SystemStats::sample);
    m_timer.start(2s);
    sample();
#ifndef __FreeBSD__
    m_temperatureFile = findTemperatureFile();
#endif
}

int SystemStats::cores() const
{
    return int(::sysconf(_SC_NPROCESSORS_ONLN));
}

void SystemStats::sample()
{
    sampleCpu();
    sampleMemory();
}

#ifdef __FreeBSD__
void SystemStats::sampleCpu()
{
    long times[CPUSTATES];
    if (!readSysctl("kern.cp_time", times))
        return;
    qint64 total = 0;
    for (const long time : times)
        total += time;
    updateCpu(times[CP_IDLE], total);
}

void SystemStats::sampleMemory()
{
    unsigned total = 0;
    unsigned free = 0;
    unsigned inactive = 0;
    if (!readSysctl("vm.stats.vm.v_page_count", total) || !readSysctl("vm.stats.vm.v_free_count", free)
        || !readSysctl("vm.stats.vm.v_inactive_count", inactive))
        return;
    const qint64 pageKiB = ::getpagesize() / 1024;
    updateMemory(total * pageKiB, (qint64(free) + inactive) * pageKiB);
}
#else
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
    updateCpu(fields[4].toLongLong() + fields[5].toLongLong(), total);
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
    updateMemory(total, available);
}
#endif

void SystemStats::updateCpu(qint64 idle, qint64 total)
{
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

void SystemStats::updateMemory(qint64 total, qint64 available)
{
    if (total <= 0 || available < 0)
        return;
    const int memory = qRound(100 * (1.0 - double(available) / double(total)));
    if (memory != m_memory) {
        m_memory = memory;
        emit memoryChanged();
    }
    const double used = double(total - available) / KiBPerGiB;
    if (used != m_memoryUsed) {
        m_memoryUsed = used;
        m_memoryTotal = double(total) / KiBPerGiB;
        emit memorySizeChanged();
    }
}

void SystemStats::refreshDetails()
{
#ifdef __FreeBSD__
    m_temperature = readTemperature();
#else
    bool ok = false;
    const int millidegrees = readLine(m_temperatureFile).toInt(&ok);
    m_temperature = ok ? qRound(millidegrees / 1000.0) : -1;
#endif

    const QStorageInfo root = QStorageInfo::root();
    const double used = double(root.bytesTotal() - root.bytesFree());
    // Rounded up, and without the space reserved for root.
    const double usable = used + double(root.bytesAvailable());
    m_disk = usable > 0 ? int(std::ceil(100 * used / usable)) : -1;
    emit detailsChanged();
}
