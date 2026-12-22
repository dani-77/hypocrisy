#include "network.h"

using namespace Qt::StringLiterals;

namespace {
const QString Service = u"org.freedesktop.NetworkManager"_s;
}

Network::Network(QObject *parent)
    : QObject(parent), m_manager(QDBusConnection::systemBus(), Service, Service),
      m_connection(QDBusConnection::systemBus(), Service, Service + ".Connection.Active"_L1),
      m_accessPoint(QDBusConnection::systemBus(), Service, Service + ".AccessPoint"_L1)
{
    connect(&m_manager, &DBusProperties::changed, this, &Network::follow);
    connect(&m_connection, &DBusProperties::changed, this, &Network::follow);
    connect(&m_accessPoint, &DBusProperties::changed, this, &Network::changed);
    m_manager.setPath(u"/org/freedesktop/NetworkManager"_s);
}

void Network::follow()
{
    m_connection.setPath(m_manager.objectPath(u"PrimaryConnection"_s));
    // The access point changes when roaming.
    m_accessPoint.setPath(kind() == Wireless ? m_connection.objectPath(u"SpecificObject"_s) : QString());
    emit changed();
}

Network::Kind Network::kind() const
{
    const QString type = m_connection.value(u"Type"_s).toString();
    if (type.isEmpty())
        return Offline;
    if (type == "802-3-ethernet"_L1)
        return Wired;
    return type == "802-11-wireless"_L1 ? Wireless : Other;
}

QString Network::name() const
{
    const QString ssid = QString::fromUtf8(m_accessPoint.value(u"Ssid"_s).toByteArray());
    return ssid.isEmpty() ? m_connection.value(u"Id"_s).toString() : ssid;
}

int Network::strength() const
{
    // A D-Bus byte.
    return m_accessPoint.value(u"Strength"_s).value<uchar>();
}
