#pragma once

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// The menu of a tray icon (com.canonical.dbusmenu), one level at a time.
class DBusMenu : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // Each { id, text, enabled, checked, submenu, separator }.
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(bool inSubmenu READ inSubmenu NOTIFY entriesChanged)

public:
    explicit DBusMenu(QObject *parent = nullptr);
    ~DBusMenu() override;

    QVariantList entries() const { return m_entries; }
    bool inSubmenu() const { return m_levels.size() > 1; }

    Q_INVOKABLE void open(const QString &service, const QString &path);
    Q_INVOKABLE void close();
    Q_INVOKABLE void enter(int id);
    Q_INVOKABLE void back();
    Q_INVOKABLE void trigger(int id);

signals:
    void entriesChanged();
    // The program quit.
    void gone();

private:
    QDBusMessage call(const QString &method, const QVariantList &arguments) const;
    void sendEvent(int id, const QString &event);
    void show();
    void fetch();
    void setEntries(const QVariantList &entries);
    void listen(bool on);

    QString m_service;
    QString m_path;
    // Ids from the root to the level on display. Empty when closed.
    QList<int> m_levels;
    QVariantList m_entries;
    QDBusServiceWatcher m_watcher;
    QTimer m_refreshTimer;
    // Replies to older requests are dropped.
    int m_request = 0;
};
