#pragma once

#include <QList>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <utility>

// Sound devices and the programs using them, through pactl, for the sound panel.
// Volume has the level in the bar. Not on FreeBSD, whose volume does not come
// from a sound server.
class Mixer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Follows the sound server only meanwhile.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool supported READ supported CONSTANT)
    // The sound server has answered.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    // As { id, name, level, muted, isDefault }.
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY changed)
    Q_PROPERTY(QVariantList inputs READ inputs NOTIFY changed)
    // Programs playing, as { id, name, detail, level, muted }.
    Q_PROPERTY(QVariantList streams READ streams NOTIFY changed)

public:
    enum Kind { Output, Input, Stream };
    Q_ENUM(Kind)

    explicit Mixer(QObject *parent = nullptr);
    ~Mixer() override;

    bool active() const { return m_active; }
    void setActive(bool active);
    static bool supported();
    bool available() const { return m_available; }
    QVariantList outputs() const { return m_lists[Output]; }
    QVariantList inputs() const { return m_lists[Input]; }
    QVariantList streams() const { return m_lists[Stream]; }

    // Percent. Also unmutes.
    Q_INVOKABLE void setLevel(Kind kind, const QString &id, int level);
    Q_INVOKABLE void setMuted(Kind kind, const QString &id, bool muted);
    // Of the devices only.
    Q_INVOKABLE void setDefault(Kind kind, const QString &id);

signals:
    void activeChanged();
    void changed();

private:
    void subscribe();
    void read();
    void parse(const QByteArray &output);
    void clear();
    // Shows a change before the server confirms it. Returns the old entry.
    QVariantMap change(Kind kind, const QString &id, const QVariantMap &values);
    void send(const QStringList &command);
    void write();

    bool m_active = false;
    bool m_available = false;
    QVariantList m_lists[3];
    QProcess m_events;
    QProcess m_reader;
    QProcess m_writer;
    // Commands for when the writer is free. One replaces an older one that sets
    // the same thing.
    QList<QStringList> m_pending;
    QTimer m_refresh;
    QTimer m_retry;
};
