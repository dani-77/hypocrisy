#pragma once

#include "dbusproperties.h"

#include <QtQml/qqmlregistration.h>

// The laptop battery, from UPower.
class Battery : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool present READ present NOTIFY changed)
    Q_PROPERTY(int level READ level NOTIFY changed)
    Q_PROPERTY(State state READ state NOTIFY changed)
    // Seconds until full or empty, or 0 when UPower cannot tell.
    Q_PROPERTY(qint64 remaining READ remaining NOTIFY changed)

public:
    // UPower's own numbers.
    enum State { Unknown, Charging, Discharging, Empty, Full, PendingCharge, PendingDischarge };
    Q_ENUM(State)

    explicit Battery(QObject *parent = nullptr);

    bool present() const;
    int level() const;
    State state() const;
    qint64 remaining() const;

signals:
    void changed();

private:
    DBusProperties m_device;
};
