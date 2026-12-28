#include "cmus.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

Cmus::Cmus(QObject *parent) : QObject(parent)
{
    // Every reply ends with an empty line.
    connect(&m_socket, &QLocalSocket::readyRead, this, [this] {
        while (m_socket.canReadLine()) {
            const QByteArray line = m_socket.readLine();
            if (line != "\n") {
                m_reply += line;
                continue;
            }
            const Reply reply = m_replies.isEmpty() ? Reply() : m_replies.dequeue();
            const QByteArray text = std::exchange(m_reply, {});
            if (reply)
                reply(text);
        }
    });
    connect(&m_socket, &QLocalSocket::disconnected, this, [this] {
        m_replies.clear();
        m_reply.clear();
        m_skipping = false;
        m_status = {};
        emit changed();
        // Nobody waits for an answer that will not come.
        emit refreshed();
    });

    m_startTimer.setInterval(250ms);
    connect(&m_startTimer, &QTimer::timeout, this, [this] {
        if (connectToCmus()) {
            m_startTimer.stop();
            refresh();
            playPending();
        } else if (++m_startAttempts >= 20) {
            m_startTimer.stop();
            m_pendingAlbum.clear();
            qWarning("cmus did not start");
        }
    });
}

bool Cmus::connectToCmus()
{
    if (running())
        return true;
    // cmus uses its configuration directory without XDG_RUNTIME_DIR.
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &path : {qEnvironmentVariable("CMUS_SOCKET"),
                                QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/cmus-socket"_L1,
                                config + "/cmus/socket"_L1}) {
        if (path.isEmpty() || !QFileInfo::exists(path))
            continue;
        m_socket.connectToServer(path);
        if (m_socket.waitForConnected(200)) {
            emit changed();
            return true;
        }
        m_socket.abort();
    }
    return false;
}

void Cmus::send(const QByteArray &command, Reply reply)
{
    m_replies.enqueue(std::move(reply));
    m_socket.write(command + '\n');
}

void Cmus::control(const QByteArray &command)
{
    if (!connectToCmus())
        return;
    send(command);
    refresh();
}

Cmus::Status Cmus::parse(const QByteArray &reply)
{
    Status status;
    for (const QByteArray &line : reply.split('\n')) {
        const auto take = [&line](const char *key, QString &value) {
            if (line.startsWith(key))
                value = QString::fromUtf8(line.sliced(qstrlen(key))).trimmed();
        };
        take("status ", status.state);
        take("file ", status.file);
        take("tag artist ", status.artist);
        take("tag title ", status.title);
        take("tag album ", status.album);
    }
    return status;
}

void Cmus::setStatus(const Status &status)
{
    if (status == m_status)
        return;
    m_status = status;
    emit changed();
}

void Cmus::refresh()
{
    if (!connectToCmus()) {
        emit refreshed();
        return;
    }
    send("status", [this](const QByteArray &reply) {
        setStatus(parse(reply));
        emit refreshed();
    });
}

QString Cmus::track() const
{
    const QString title = m_status.title.isEmpty() ? QFileInfo(m_status.file).completeBaseName() : m_status.title;
    return m_status.artist.isEmpty() || title.isEmpty() ? title : m_status.artist + u" — "_s + title;
}

void Cmus::start()
{
    if (m_startTimer.isActive())
        return;
    if (connectToCmus()) {
        refresh();
        return;
    }
    if (QStandardPaths::findExecutable(u"cmus"_s).isEmpty()) {
        qWarning("cmus is not installed");
        m_pendingAlbum.clear();
        return;
    }
    // tmux and screen let the user open it later with `tmux attach -t cmus`.
    static const QString script = uR"(
        if command -v tmux >/dev/null && tmux new-session -d -s cmus cmus; then exit; fi
        if command -v screen >/dev/null && screen -dmS cmus cmus; then exit; fi
        exec "$1" --host-cmus
    )"_s;
    // A package upgrade replaces the file of a running program.
    QString self = QCoreApplication::applicationFilePath();
    if (self.endsWith(" (deleted)"_L1))
        self.chop(10);
    QProcess process;
    process.setProgram(u"sh"_s);
    process.setArguments({u"-c"_s, script, u"sh"_s, self});
    process.setWorkingDirectory(QDir::homePath());
    process.setStandardInputFile(QProcess::nullDevice());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.startDetached();
    m_startAttempts = 0;
    m_startTimer.start();
}

void Cmus::skipAlbum(int direction)
{
    if (m_skipping || !connectToCmus())
        return;
    m_skipping = true;
    send("status", [this, direction](const QByteArray &reply) {
        const Status status = parse(reply);
        if (status.state == "stopped"_L1) {
            m_skipping = false;
            return;
        }
        skipTrack(direction > 0 ? "player-next" : "player-prev", status, 300);
    });
}

// cmus has no command for this: move by one track until the album changes.
void Cmus::skipTrack(const QByteArray &command, const Status &from, int left)
{
    send(command);
    awaitTrack(command, from, left, 25);
}

// After quick commands cmus reports the old track for a moment. It also stays
// on it when there is no other.
void Cmus::awaitTrack(const QByteArray &command, const Status &from, int left, int polls)
{
    send("status", [this, command, from, left, polls](const QByteArray &reply) {
        const Status status = parse(reply);
        if (status.file == from.file && polls > 0) {
            QTimer::singleShot(20ms, this, [this, command, from, left, polls] {
                if (running())
                    awaitTrack(command, from, left, polls - 1);
            });
            return;
        }
        if (status.file != from.file && status.albumKey() == from.albumKey() && left > 0
            && status.state != "stopped"_L1) {
            skipTrack(command, status, left - 1);
            return;
        }
        m_skipping = false;
        setStatus(status);
    });
}

void Cmus::playAlbum(const QString &path)
{
    // Commands are lines, so such a path cannot be sent.
    if (path.isEmpty() || path.contains(u'\n'))
        return;
    m_pendingAlbum = path;
    if (connectToCmus())
        playPending();
    else
        start();
}

void Cmus::playPending()
{
    const QString path = std::exchange(m_pendingAlbum, {});
    if (path.isEmpty())
        return;
    send("clear -q");
    send("add -q " + path.toUtf8());
    playQueued(100);
}

// cmus adds files in the background, and refuses to save the queue meanwhile.
void Cmus::playQueued(int attempts)
{
    send("save -q -", [this, attempts](const QByteArray &queue) {
        const bool adding = queue.startsWith("Error");
        if ((adding || queue.trimmed().isEmpty()) && attempts > 0) {
            QTimer::singleShot(50ms, this, [this, attempts] {
                if (running())
                    playQueued(attempts - 1);
            });
            return;
        }
        // Still adding after all that time: play what there is.
        if (queue.trimmed().isEmpty())
            return;
        send("player-next");
        send("player-play");
        refresh();
    });
}
