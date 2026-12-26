#include "brightness.h"

#include <QDir>
#include <QScopeGuard>

#include <algorithm>
#include <cstdlib>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/backlight.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {
// Levels are already in percent: see backlight(9).
constexpr int MaxLevel = 100;

int openDevice(const QString &path)
{
    return path.isEmpty() ? -1 : ::open(QFile::encodeName(path).constData(), O_RDWR | O_CLOEXEC);
}

// The first screen, and not a keyboard.
QString findPanel()
{
    const QDir directory(u"/dev/backlight"_s);
    for (const QString &name : directory.entryList(QDir::System | QDir::Files | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString path = directory.filePath(name);
        const int fd = openDevice(path);
        if (fd < 0)
            continue;
        const auto closeDevice = qScopeGuard([fd] { ::close(fd); });
        backlight_info info{};
        if (::ioctl(fd, BACKLIGHTGETINFO, &info) == 0 && info.type == BACKLIGHT_TYPE_PANEL)
            return path;
    }
    return {};
}
}

Brightness::Brightness(QObject *parent) : QObject(parent)
{
    m_device = findPanel();
    refresh();
}

void Brightness::setLevel(int raw, int max)
{
    const int level = raw >= 0 && max > 0 ? qRound(100.0 * raw / max) : -1;
    if (level == m_level)
        return;
    m_level = level;
    emit levelChanged();
}

void Brightness::refresh()
{
    // The graphics driver may have been loaded after the shell started.
    if (m_device.isEmpty())
        m_device = findPanel();
    const int fd = openDevice(m_device);
    backlight_props props{};
    const bool ok = fd >= 0 && ::ioctl(fd, BACKLIGHTGETSTATUS, &props) == 0;
    if (fd >= 0)
        ::close(fd);
    setLevel(ok ? int(props.brightness) : -1, MaxLevel);
}

void Brightness::adjust(int percent)
{
    const int fd = openDevice(m_device);
    if (fd < 0)
        return;
    const auto closeDevice = qScopeGuard([fd] { ::close(fd); });
    backlight_props props{};
    if (percent == 0 || ::ioctl(fd, BACKLIGHTGETSTATUS, &props) != 0)
        return;

    const int current = int(props.brightness);
    // 0 turns some backlights off, so stop at 1.
    int target = std::clamp(current + percent, std::min(1, current), MaxLevel);
    // Some panels only take a few levels: move to the next one that is far enough.
    const auto *levels = props.levels;
    const auto *end = levels + std::min<uint32_t>(props.nlevels, BACKLIGHTMAXLEVELS);
    int best = -1;
    for (const auto *level = levels; level != end; ++level) {
        const int value = int(*level);
        if (percent > 0 ? value >= target && (best < 0 || value < best)
                        : value > 0 && value <= target && value > best)
            best = value;
    }
    if (levels != end)
        target = best >= 0 ? best : current;

    props.brightness = uint32_t(target);
    if (::ioctl(fd, BACKLIGHTUPDATESTATUS, &props) == 0)
        setLevel(target, MaxLevel);
}
