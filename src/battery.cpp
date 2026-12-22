#include "battery.h"

using namespace Qt::StringLiterals;

namespace {
constexpr uint TypeBattery = 2;
}

Battery::Battery(QObject *parent)
    : QObject(parent),
      m_device(QDBusConnection::systemBus(), u"org.freedesktop.UPower"_s, u"org.freedesktop.UPower.Device"_s)
{
    connect(&m_device, &DBusProperties::changed, this, &Battery::changed);
    m_device.setPath(u"/org/freedesktop/UPower/devices/DisplayDevice"_s);
}

bool Battery::present() const
{
    return m_device.value(u"Type"_s).toUInt() == TypeBattery && m_device.value(u"IsPresent"_s).toBool();
}

int Battery::level() const
{
    return qRound(m_device.value(u"Percentage"_s).toDouble());
}

Battery::State Battery::state() const
{
    const uint state = m_device.value(u"State"_s).toUInt();
    return state <= PendingDischarge ? State(state) : Unknown;
}

qint64 Battery::remaining() const
{
    switch (state()) {
    case Charging: return m_device.value(u"TimeToFull"_s).toLongLong();
    case Discharging: return m_device.value(u"TimeToEmpty"_s).toLongLong();
    default: return 0;
    }
}
