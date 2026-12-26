#include "volume.h"

#include "soundcard.h"

using namespace std::chrono_literals;

Volume::Volume(QObject *parent) : QObject(parent)
{
    // The mixer does not tell when another program changes it.
    connect(&m_refresh, &QTimer::timeout, this, &Volume::read);
    m_refresh.start(2s);
    read();
}

Volume::~Volume() = default;

void Volume::read()
{
    int level = -1;
    int muted = 0;
    mixerRead(&level, &muted);
    update(level, muted);
}

void Volume::update(int level, bool muted)
{
    if (level == m_level && muted == m_muted)
        return;
    m_level = level;
    m_muted = muted;
    emit changed();
}

void Volume::adjust(int percent)
{
    if (percent != 0)
        mixerMove(percent);
    read();
}

void Volume::toggleMute()
{
    mixerToggleMute();
    read();
}
