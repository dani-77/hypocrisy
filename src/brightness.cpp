#include "brightness.h"

#include <QDir>
#include <QFile>
#include <QProcess>

#include <algorithm>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {
const QString Root = u"/sys/class/backlight"_s;
}

Brightness::Brightness(QObject *parent) : QObject(parent)
{
    m_device = QDir(Root).entryList(QDir::Dirs | QDir::NoDotAndDotDot).value(0);
    refresh();
}

int Brightness::read(const char *name) const
{
    QFile file(Root + u'/' + m_device + u'/' + QLatin1StringView(name));
    if (m_device.isEmpty() || !file.open(QIODevice::ReadOnly))
        return -1;
    bool ok = false;
    const int value = file.readAll().trimmed().toInt(&ok);
    return ok ? value : -1;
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
    setLevel(read("brightness"), read("max_brightness"));
}

void Brightness::adjust(int percent)
{
    const int raw = read("brightness");
    const int max = read("max_brightness");
    if (raw < 0 || max <= 0 || percent == 0)
        return;
    // Some panels only have a few levels: always move by at least one.
    const int step = std::max(1, qRound(max * std::abs(percent) / 100.0));
    // 0 turns some backlights off, so stop at 1.
    const int target = std::clamp(percent > 0 ? raw + step : raw - step, std::min(1, raw), max);

    QFile file(Root + u'/' + m_device + "/brightness"_L1);
    if (file.open(QIODevice::WriteOnly) && file.write(QByteArray::number(target)) > 0 && file.flush()) {
        file.close();
        refresh();
        return;
    }
    // Without write access, brightnessctl may have it.
    QProcess::startDetached(u"brightnessctl"_s, {u"-q"_s, u"-c"_s, u"backlight"_s, u"-d"_s, m_device,
                                                 u"set"_s, QString::number(target)});
    setLevel(target, max);
}
