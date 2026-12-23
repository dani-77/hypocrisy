#include "powerprofile.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>

using namespace Qt::StringLiterals;

namespace {
const QString Service = u"org.freedesktop.UPower.PowerProfiles"_s;
const QString Path = u"/org/freedesktop/UPower/PowerProfiles"_s;
}

PowerProfile::PowerProfile(QObject *parent)
    : QObject(parent), m_daemon(QDBusConnection::systemBus(), Service, Service)
{
    connect(&m_daemon, &DBusProperties::changed, this, &PowerProfile::changed);
    m_daemon.setPath(Path);
}

QString PowerProfile::current() const
{
    return m_daemon.value(u"ActiveProfile"_s).toString();
}

QStringList PowerProfile::available() const
{
    const auto profiles = qdbus_cast<QList<QVariantMap>>(m_daemon.value(u"Profiles"_s));
    QStringList names;
    for (const QString &name : {u"performance"_s, u"balanced"_s, u"power-saver"_s}) {
        for (const QVariantMap &profile : profiles) {
            if (profile.value(u"Profile"_s).toString() == name)
                names << name;
        }
    }
    return names;
}

void PowerProfile::cycle()
{
    const QStringList names = available();
    if (names.isEmpty()) {
        qWarning("Cannot change the power profile: power-profiles-daemon is not running.");
        return;
    }
    const QString next = names[(names.indexOf(current()) + 1) % names.size()];
    QDBusMessage call = QDBusMessage::createMethodCall(Service, Path, u"org.freedesktop.DBus.Properties"_s, u"Set"_s);
    call << Service << u"ActiveProfile"_s << QVariant::fromValue(QDBusVariant(next));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<> reply = *watcher;
        if (reply.isError())
            qWarning("Cannot change the power profile: %s", qPrintable(reply.error().message()));
        emit cycled();
    });
}
