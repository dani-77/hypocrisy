#include "systemtray.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>

using namespace Qt::StringLiterals;

SystemTray::SystemTray(QObject *parent) : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    m_watcher.setConnection(bus);
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, &SystemTray::remove);

    if (!bus.isConnected() || !bus.registerObject(u"/StatusNotifierWatcher"_s, this, QDBusConnection::ExportScriptableContents)) {
        qWarning("No tray: cannot use the session bus");
        return;
    }
    // If another tray is running, this one takes over when it quits.
    const auto reply = bus.interface()->registerService(u"org.kde.StatusNotifierWatcher"_s,
                                                        QDBusConnectionInterface::QueueService);
    if (reply.value() == QDBusConnectionInterface::ServiceQueued)
        qWarning("Another tray is running; waiting for it to quit");
    emit StatusNotifierHostRegistered();
}

QList<TrayItem *> SystemTray::items() const
{
    QList<TrayItem *> ready;
    for (TrayItem *item : m_items) {
        if (item->ready())
            ready << item;
    }
    return ready;
}

QStringList SystemTray::registeredItems() const
{
    QStringList ids;
    for (const TrayItem *item : m_items)
        ids << item->service() + item->path();
    return ids;
}

void SystemTray::RegisterStatusNotifierItem(const QString &serviceOrPath)
{
    if (!calledFromDBus())
        return;
    // Ayatana indicators send a path, everyone else a bus name.
    const bool isPath = serviceOrPath.startsWith(u'/');
    const QString service = isPath ? message().service() : serviceOrPath;
    const QString path = isPath ? serviceOrPath : u"/StatusNotifierItem"_s;
    // A name nobody owns would never be removed.
    if (!connection().interface()->isServiceRegistered(service)) {
        sendErrorReply(QDBusError::InvalidArgs, u"No such service: "_s + service);
        return;
    }
    for (const TrayItem *item : m_items) {
        if (item->service() == service && item->path() == path)
            return;
    }

    auto *item = new TrayItem(service, path, this);
    m_items << item;
    m_watcher.addWatchedService(service);
    connect(item, &TrayItem::readyChanged, this, &SystemTray::itemsChanged);
    emit StatusNotifierItemRegistered(service + path);
}

void SystemTray::remove(const QString &service)
{
    m_watcher.removeWatchedService(service);
    QList<TrayItem *> gone;
    m_items.removeIf([&](TrayItem *item) {
        if (item->service() != service)
            return false;
        gone << item;
        return true;
    });
    // QML lets go of them before they are deleted.
    emit itemsChanged();
    for (TrayItem *item : gone) {
        emit StatusNotifierItemUnregistered(service + item->path());
        item->disconnect(this);
        item->deleteLater();
    }
}
