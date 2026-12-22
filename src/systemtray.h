#pragma once

#include "trayitem.h"

#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// The tray: programs register their StatusNotifier icons here over D-Bus.
class SystemTray : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QList<TrayItem *> items READ items NOTIFY itemsChanged)
    // For the programs.
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ registeredItems SCRIPTABLE true)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ hostRegistered CONSTANT SCRIPTABLE true)
    Q_PROPERTY(int ProtocolVersion READ protocolVersion CONSTANT SCRIPTABLE true)

public:
    explicit SystemTray(QObject *parent = nullptr);

    // Those that have answered, oldest first.
    QList<TrayItem *> items() const;
    QStringList registeredItems() const;
    bool hostRegistered() const { return true; }
    int protocolVersion() const { return 0; }

    Q_SCRIPTABLE void RegisterStatusNotifierItem(const QString &serviceOrPath);
    Q_SCRIPTABLE void RegisterStatusNotifierHost(const QString &) {}

signals:
    void itemsChanged();
    Q_SCRIPTABLE void StatusNotifierItemRegistered(const QString &id);
    Q_SCRIPTABLE void StatusNotifierItemUnregistered(const QString &id);
    Q_SCRIPTABLE void StatusNotifierHostRegistered();

private:
    void remove(const QString &service);

    QDBusServiceWatcher m_watcher;
    QList<TrayItem *> m_items;
};
