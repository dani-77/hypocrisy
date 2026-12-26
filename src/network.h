#pragma once

#ifdef __FreeBSD__
#include <QObject>
#include <QTimer>
#else
#include "dbusproperties.h"
#endif

#include <QtQml/qqmlregistration.h>

// The connection that carries the default route, from NetworkManager. On
// FreeBSD, from the kernel (src/freebsd/network.cpp).
class Network : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(Kind kind READ kind NOTIFY changed)
    // Wi-Fi network, or the connection's name.
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // Wi-Fi signal in percent.
    Q_PROPERTY(int strength READ strength NOTIFY changed)

public:
    enum Kind { Offline, Wired, Wireless, Other };
    Q_ENUM(Kind)

    explicit Network(QObject *parent = nullptr);

    Kind kind() const;
    QString name() const;
    int strength() const;

signals:
    void changed();

private:
    void follow();

#ifdef __FreeBSD__
    QTimer m_timer;
    Kind m_kind = Offline;
    QString m_name;
    int m_strength = 0;
#else
    DBusProperties m_manager;
    DBusProperties m_connection;
    DBusProperties m_accessPoint;
#endif
};
