#pragma once

#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QVariantMap>

// The properties of one D-Bus object, kept up to date.
class DBusProperties : public QObject
{
    Q_OBJECT

public:
    DBusProperties(const QDBusConnection &bus, const QString &service, const QString &interface,
                   QObject *parent = nullptr);
    ~DBusProperties() override;

    // Follow another object. An empty path or "/" follows none.
    void setPath(const QString &path);
    // For objects that do not send PropertiesChanged.
    void refresh() { fetch(); }

    // Empty while the object or its service is not there.
    const QVariantMap &values() const { return m_values; }
    QVariant value(const QString &name) const { return m_values.value(name); }
    // An object path property, as a string.
    QString objectPath(const QString &name) const;

signals:
    void changed();

private slots:
    void update(const QString &interface, const QVariantMap &values, const QStringList &invalidated);

private:
    void listen(bool on);
    void fetch();
    void clear();

    QDBusConnection m_bus;
    QDBusServiceWatcher m_watcher;
    QString m_service;
    QString m_interface;
    QString m_path;
    QVariantMap m_values;
    // Replies to older requests are dropped.
    int m_request = 0;
};
