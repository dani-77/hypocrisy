#pragma once

#include "dbusproperties.h"

#include <QtQml/qqmlregistration.h>

// The power profile, from power-profiles-daemon.
class PowerProfile : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // "performance", "balanced" or "power-saver". Empty without the daemon.
    Q_PROPERTY(QString current READ current NOTIFY changed)

public:
    explicit PowerProfile(QObject *parent = nullptr);

    QString current() const;

    // Switch to the next profile this computer has.
    Q_INVOKABLE void cycle();

signals:
    void changed();
    // The daemon has answered cycle().
    void cycled();

private:
    QStringList available() const;

    DBusProperties m_daemon;
};
