#include "ipc.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QQmlEngine>
#include <QStandardPaths>

#include <cstdio>

using namespace Qt::StringLiterals;

namespace {
constexpr int Timeout = 2000;

struct Command {
    const char *target;
    const char *action;
    bool path = false; // takes a file as its argument
};

constexpr Command Commands[] = {
    {"launcher", "open"},    {"launcher", "close"},  {"launcher", "toggle"},
    {"dashboard", "open"},   {"dashboard", "close"}, {"dashboard", "toggle"},
    {"calendar", "open"},    {"calendar", "close"},  {"calendar", "toggle"},
    {"music", "open"},       {"music", "close"},     {"music", "toggle"},
    {"music", "play-pause"}, {"music", "next"},      {"music", "previous"},
    {"session", "open"},     {"session", "close"},   {"session", "toggle"},
    {"monitor", "open"},     {"monitor", "close"},   {"monitor", "toggle"},
    {"volume", "up"},        {"volume", "down"},     {"volume", "mute"},  {"volume", "show"},
    {"sound", "open"},       {"sound", "close"},     {"sound", "toggle"},
    {"notifications", "open"},  {"notifications", "close"}, {"notifications", "toggle"},
    {"notifications", "clear"}, {"notifications", "dnd"},
    {"settings", "open"},    {"settings", "close"},  {"settings", "toggle"},
    {"brightness", "up"},    {"brightness", "down"}, {"brightness", "show"},
    {"power", "cycle"},      {"power", "show"},
    {"wallpaper", "open"},   {"wallpaper", "close"}, {"wallpaper", "toggle"},
    {"wallpaper", "random"}, {"wallpaper", "clear"}, {"wallpaper", "reload"},
    {"wallpaper", "set", true},
};

const Command *find(const QStringList &words)
{
    for (const Command &command : Commands) {
        if (words.value(0) == QLatin1StringView(command.target)
            && words.value(1) == QLatin1StringView(command.action)
            && words.size() == (command.path ? 3 : 2))
            return &command;
    }
    return nullptr;
}

QString socketPath()
{
    const QString wayland = qEnvironmentVariable("WAYLAND_DISPLAY");
    // It can be a path.
    if (!wayland.isEmpty()) {
        return QDir(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation))
            .filePath("hypocrisy-"_L1 + QFileInfo(wayland).fileName() + ".sock"_L1);
    }
    // ":0.1" and ":0" are the same server.
    QString display = qEnvironmentVariable("DISPLAY");
    const qsizetype screen = display.indexOf(u'.', display.lastIndexOf(u':'));
    if (screen >= 0)
        display.truncate(screen);
    display.replace(u'/', u'_');
    return QDir(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation))
        .filePath("hypocrisy"_L1 + display + ".sock"_L1);
}

int fail(const QString &message, int code)
{
    std::fprintf(stderr, "hypocrisy: %s\n", qPrintable(message));
    return code;
}
}

Ipc *Ipc::s_instance = nullptr;

Ipc::Ipc(QObject *parent) : QObject(parent)
{
    s_instance = this;
    connect(&m_server, &QLocalServer::newConnection, this, &Ipc::accept);
}

Ipc *Ipc::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString Ipc::usage()
{
    QString text = u"Commands for the running shell:\n"_s;
    QLatin1StringView previous;
    for (const Command &command : Commands) {
        const QLatin1StringView target(command.target);
        text += target == previous ? "|"_L1 : (previous.isEmpty() ? "  "_L1 : "\n  "_L1) + target + u' ';
        text += QLatin1StringView(command.action);
        if (command.path)
            text += " FILE"_L1;
        previous = target;
    }
    return text;
}

int Ipc::send(const QStringList &words)
{
    const Command *command = find(words);
    if (!command)
        return fail(u"unknown command\n"_s + usage(), 2);
    QStringList message = words;
    if (command->path) {
        const QFileInfo file(words.last());
        if (!file.isFile())
            return fail(u"no such file: "_s + words.last(), 1);
        message.last() = file.absoluteFilePath();
    }

    QLocalSocket socket;
    socket.connectToServer(socketPath());
    if (!socket.waitForConnected(Timeout))
        return fail(u"the shell is not running on this display"_s, 1);
    socket.write(QJsonDocument(QJsonArray::fromStringList(message)).toJson(QJsonDocument::Compact) + '\n');
    while (!socket.canReadLine()) {
        if (!socket.waitForReadyRead(Timeout))
            return fail(u"the shell did not answer"_s, 1);
    }
    return socket.readLine() == "ok\n" ? 0 : fail(u"the running shell does not know this command"_s, 1);
}

bool Ipc::listen()
{
    const QString path = socketPath();
    // listen() replaces an existing socket, so ask first who is behind it. One
    // left by a killed shell refuses the connection.
    QLocalSocket probe;
    probe.connectToServer(path);
    if (probe.waitForConnected(Timeout))
        return false;
    QLocalServer::removeServer(path);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(path))
        qWarning("Cannot listen on %s: %s", qPrintable(path), qPrintable(m_server.errorString()));
    return true;
}

void Ipc::accept()
{
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        const auto read = [this, socket] {
            if (!socket->canReadLine())
                return;
            QStringList words;
            for (const QJsonValue &word : QJsonDocument::fromJson(socket->readLine()).array())
                words << word.toString();
            const bool known = find(words);
            socket->write(known ? "ok\n" : "unknown\n");
            socket->disconnectFromServer();
            if (known)
                emit received(words[0], words[1], words.value(2));
        };
        connect(socket, &QLocalSocket::readyRead, this, read);
        read();
    }
}
