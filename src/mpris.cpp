#include "mpris.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
const QString Prefix = u"org.mpris.MediaPlayer2."_s;
const QString Path = u"/org/mpris/MediaPlayer2"_s;
const QString PlayerInterface = u"org.mpris.MediaPlayer2.Player"_s;

bool isPlayer(const QString &service)
{
    // playerctld repeats the other players.
    return service.startsWith(Prefix) && service != Prefix + "cmus"_L1 && service != Prefix + "playerctld"_L1;
}
}

Mpris::Player::Player(const QString &service)
    : service(service), root(QDBusConnection::sessionBus(), service, u"org.mpris.MediaPlayer2"_s),
      state(QDBusConnection::sessionBus(), service, PlayerInterface)
{
}

bool Mpris::Player::playing() const
{
    return state.value(u"PlaybackStatus"_s).toString() == "Playing"_L1;
}

bool Mpris::Player::usable() const
{
    // Browsers and players keep the service with nothing open.
    const QString status = state.value(u"PlaybackStatus"_s).toString();
    return status == "Playing"_L1 || status == "Paused"_L1;
}

Mpris::Mpris(QObject *parent) : QObject(parent)
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    m_watcher.setConnection(bus);
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration);
    m_watcher.addWatchedService(u"org.mpris.MediaPlayer2*"_s);
    connect(&m_watcher, &QDBusServiceWatcher::serviceRegistered, this, &Mpris::add);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, &Mpris::remove);

    auto *names = new QDBusPendingCallWatcher(bus.interface()->asyncCall(u"ListNames"_s), this);
    connect(names, &QDBusPendingCallWatcher::finished, this, [this, names] {
        names->deleteLater();
        const QDBusPendingReply<QStringList> reply = *names;
        if (reply.isError())
            return;
        for (const QString &service : reply.value())
            add(service);
    });
}

Mpris::~Mpris()
{
    qDeleteAll(m_players);
}

void Mpris::add(const QString &service)
{
    const bool known = std::any_of(m_players.cbegin(), m_players.cend(),
                                   [&](const Player *player) { return player->service == service; });
    if (known || !isPlayer(service))
        return;
    auto *player = new Player(service);
    m_players << player;
    connect(&player->state, &DBusProperties::changed, this, [this, player] { update(player); });
    connect(&player->root, &DBusProperties::changed, this, &Mpris::changed);
    player->root.setPath(Path);
    player->state.setPath(Path);
}

void Mpris::remove(const QString &service)
{
    const auto found = std::find_if(m_players.cbegin(), m_players.cend(),
                                    [&](const Player *player) { return player->service == service; });
    if (found == m_players.cend())
        return;
    Player *player = *found;
    m_players.erase(found);
    choose();
    // Not at once: this can come from one of its own signals.
    player->root.disconnect(this);
    player->state.disconnect(this);
    QMetaObject::invokeMethod(this, [player] { delete player; }, Qt::QueuedConnection);
}

void Mpris::update(Player *player)
{
    const bool playing = player->playing();
    if (playing && !player->wasPlaying)
        m_players.move(m_players.indexOf(player), 0);
    player->wasPlaying = playing;
    choose();
}

// Whatever plays, and otherwise the last one that did.
void Mpris::choose()
{
    const auto find = [this](auto &&wanted) {
        const auto found = std::find_if(m_players.cbegin(), m_players.cend(), wanted);
        return found == m_players.cend() ? nullptr : *found;
    };
    m_current = find([](const Player *player) { return player->playing(); });
    if (!m_current)
        m_current = find([](const Player *player) { return player->usable(); });
    emit changed();
}

bool Mpris::playing() const
{
    return m_current && m_current->playing();
}

QVariantMap Mpris::metadata() const
{
    return m_current ? qdbus_cast<QVariantMap>(m_current->state.value(u"Metadata"_s)) : QVariantMap();
}

QString Mpris::track() const
{
    const QVariantMap data = metadata();
    const QString title = data.value(u"xesam:title"_s).toString().simplified();
    const QString artist = data.value(u"xesam:artist"_s).toStringList().join(u", "_s).simplified();
    if (title.isEmpty())
        return player();
    return artist.isEmpty() ? title : artist + u" — "_s + title;
}

QString Mpris::player() const
{
    if (!m_current)
        return {};
    const QString identity = m_current->root.value(u"Identity"_s).toString().simplified();
    return identity.isEmpty() ? m_current->service.sliced(Prefix.size()).section(u'.', 0, 0) : identity;
}

QUrl Mpris::cover() const
{
    const QUrl url(metadata().value(u"mpris:artUrl"_s).toString());
    return url.isLocalFile() ? url : QUrl();
}

bool Mpris::allows(const QString &property) const
{
    return m_current && m_current->state.value(property).toBool();
}

void Mpris::call(const QString &method)
{
    if (m_current) {
        QDBusConnection::sessionBus().asyncCall(
            QDBusMessage::createMethodCall(m_current->service, Path, PlayerInterface, method));
    }
}

void Mpris::togglePlay()
{
    call(u"PlayPause"_s);
}

void Mpris::next()
{
    if (canGoNext())
        call(u"Next"_s);
}

void Mpris::previous()
{
    if (canGoPrevious())
        call(u"Previous"_s);
}
