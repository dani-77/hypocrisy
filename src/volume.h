#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Default sink volume, followed and changed through pactl. On
// FreeBSD, the volume of the default sound card (src/freebsd/volume.cpp).
class Volume : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Percent, or -1 when there is no sound server.
    Q_PROPERTY(int level READ level NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)

public:
    explicit Volume(QObject *parent = nullptr);
    ~Volume() override;

    int level() const { return m_level; }
    bool muted() const { return m_muted; }

    Q_INVOKABLE void adjust(int percent);
    Q_INVOKABLE void toggleMute();

signals:
    void changed();

private:
    void read();
#ifndef __FreeBSD__
    void subscribe();
    void write();
#endif
    void update(int level, bool muted);

#ifndef __FreeBSD__
    QProcess m_events;
    QProcess m_reader;
    QProcess m_writer;
    // Changes to send when the writer is free. Only the last volume counts.
    int m_pendingLevel = -1;
    bool m_pendingMute = false;
    QTimer m_retry;
#endif
    QTimer m_refresh;
    int m_level = -1;
    bool m_muted = false;
};
