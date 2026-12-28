#pragma once

#include <QLocalSocket>
#include <QObject>
#include <QQueue>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <functional>

// The cmus music player, through its control socket.
class Cmus : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    // "Artist — Title", empty when stopped.
    Q_PROPERTY(QString track READ track NOTIFY changed)

public:
    explicit Cmus(QObject *parent = nullptr);

    bool running() const { return m_socket.state() == QLocalSocket::ConnectedState; }
    bool playing() const { return m_status.state == u"playing"; }
    QString track() const;

    // Answers with refreshed(), also when cmus is not running.
    Q_INVOKABLE void refresh();
    // Starts cmus without a window if it is not running.
    Q_INVOKABLE void start();
    Q_INVOKABLE void togglePlay() { control(QByteArrayLiteral("player-pause")); }
    Q_INVOKABLE void next() { control(QByteArrayLiteral("player-next")); }
    Q_INVOKABLE void previous() { control(QByteArrayLiteral("player-prev")); }
    // 1 for the next album, -1 for the previous one.
    Q_INVOKABLE void skipAlbum(int direction);
    // Queues a directory and plays it.
    Q_INVOKABLE void playAlbum(const QString &path);

signals:
    void changed();
    void refreshed();

private:
    struct Status {
        QString state;
        QString file;
        QString artist;
        QString title;
        QString album;
        // The directory stands for an album without a tag.
        QString albumKey() const { return album.isEmpty() ? file.section(u'/', 0, -2) : album; }
        bool operator==(const Status &) const = default;
    };
    using Reply = std::function<void(const QByteArray &)>;

    static Status parse(const QByteArray &reply);
    bool connectToCmus();
    void send(const QByteArray &command, Reply reply = {});
    void control(const QByteArray &command);
    void setStatus(const Status &status);
    void skipTrack(const QByteArray &command, const Status &from, int left);
    void awaitTrack(const QByteArray &command, const Status &from, int left, int polls);
    void playPending();
    void playQueued(int attempts);

    QLocalSocket m_socket;
    QQueue<Reply> m_replies;
    QByteArray m_reply;
    Status m_status;
    bool m_skipping = false;
    QTimer m_startTimer;
    int m_startAttempts = 0;
    QString m_pendingAlbum;
};
