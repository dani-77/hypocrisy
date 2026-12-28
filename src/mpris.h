#pragma once

#include "dbusproperties.h"

#include <QDBusServiceWatcher>
#include <QList>
#include <QObject>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

// The media player in use, such as a browser or mpv, through MPRIS. cmus is left
// to Cmus, which can do more with it.
class Mpris : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // There is a player with something to play.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    // "Artist — Title", or the player's name without either.
    Q_PROPERTY(QString track READ track NOTIFY changed)
    // The player's name.
    Q_PROPERTY(QString player READ player NOTIFY changed)
    // The cover, or empty. Only local files: the shell does not download them.
    Q_PROPERTY(QUrl cover READ cover NOTIFY changed)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY changed)
    Q_PROPERTY(bool canGoPrevious READ canGoPrevious NOTIFY changed)

public:
    explicit Mpris(QObject *parent = nullptr);
    ~Mpris() override;

    bool available() const { return m_current; }
    bool playing() const;
    QString track() const;
    QString player() const;
    QUrl cover() const;
    bool canGoNext() const { return allows(QStringLiteral("CanGoNext")); }
    bool canGoPrevious() const { return allows(QStringLiteral("CanGoPrevious")); }

    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

signals:
    void changed();

private:
    struct Player {
        explicit Player(const QString &service);
        bool playing() const;
        bool usable() const;

        QString service;
        DBusProperties root;
        DBusProperties state;
        bool wasPlaying = false;
    };

    void add(const QString &service);
    void remove(const QString &service);
    void update(Player *player);
    void choose();
    bool allows(const QString &property) const;
    QVariantMap metadata() const;
    void call(const QString &method);

    QDBusServiceWatcher m_watcher;
    // The one that started playing last goes first.
    QList<Player *> m_players;
    Player *m_current = nullptr;
};
