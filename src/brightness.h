#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

// Backlight of the built-in screen, through /sys/class/backlight. On
// FreeBSD, through backlight(4) (src/freebsd/brightness.cpp).
class Brightness : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Percent, or -1 without a backlight.
    Q_PROPERTY(int level READ level NOTIFY levelChanged)

public:
    explicit Brightness(QObject *parent = nullptr);

    int level() const { return m_level; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void adjust(int percent);

signals:
    void levelChanged();

private:
#ifndef __FreeBSD__
    int read(const char *name) const;
#endif
    void setLevel(int raw, int max);

    QString m_device;
    int m_level = -1;
};
