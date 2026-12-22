#include "dbusproperties.h"

#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

namespace {
const QString PropertiesInterface = u"org.freedesktop.DBus.Properties"_s;
}

DBusProperties::DBusProperties(const QDBusConnection &bus, const QString &service, const QString &interface,
                               QObject *parent)
    : QObject(parent), m_bus(bus), m_watcher(service, bus, QDBusServiceWatcher::WatchForOwnerChange),
      m_service(service), m_interface(interface)
{
    connect(&m_watcher, &QDBusServiceWatcher::serviceRegistered, this, &DBusProperties::fetch);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, &DBusProperties::clear);
}

DBusProperties::~DBusProperties()
{
    listen(false);
}

void DBusProperties::listen(bool on)
{
    if (m_path.isEmpty())
        return;
    const QString signal = u"PropertiesChanged"_s;
    const char *slot = SLOT(update(QString, QVariantMap, QStringList));
    if (on)
        m_bus.connect(m_service, m_path, PropertiesInterface, signal, this, slot);
    else
        m_bus.disconnect(m_service, m_path, PropertiesInterface, signal, this, slot);
}

void DBusProperties::setPath(const QString &path)
{
    const QString wanted = path == "/"_L1 ? QString() : path;
    if (wanted == m_path)
        return;
    listen(false);
    m_path = wanted;
    listen(true);
    clear();
    fetch();
}

QString DBusProperties::objectPath(const QString &name) const
{
    return value(name).value<QDBusObjectPath>().path();
}

void DBusProperties::fetch()
{
    const int request = ++m_request;
    if (m_path.isEmpty())
        return;
    QDBusMessage call = QDBusMessage::createMethodCall(m_service, m_path, PropertiesInterface, u"GetAll"_s);
    call << m_interface;
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, request, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        if (request != m_request || reply.isError())
            return;
        m_values = reply.value();
        emit changed();
    });
}

void DBusProperties::clear()
{
    ++m_request;
    if (m_values.isEmpty())
        return;
    m_values.clear();
    emit changed();
}

void DBusProperties::update(const QString &interface, const QVariantMap &values, const QStringList &invalidated)
{
    if (interface != m_interface)
        return;
    if (!invalidated.isEmpty())
        fetch();
    // Before the first full reply there is nothing to update.
    if (m_values.isEmpty() || values.isEmpty())
        return;
    m_values.insert(values);
    emit changed();
}
