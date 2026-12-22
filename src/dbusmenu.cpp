#include "dbusmenu.h"

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
const QString Interface = u"com.canonical.dbusmenu"_s;

// "_File" underlines the F, and "__" is an underscore.
QString withoutMnemonic(const QString &label)
{
    QString text;
    for (qsizetype i = 0; i < label.size(); ++i) {
        if (label[i] == u'_' && ++i == label.size())
            break;
        text += label[i];
    }
    return text;
}

QVariantMap readEntry(const QDBusArgument &argument)
{
    int id = 0;
    QVariantMap properties;
    argument.beginStructure();
    argument >> id >> properties;
    // Its own children are read when it is opened.
    argument.endStructure();
    if (!properties.value(u"visible"_s, true).toBool())
        return {};
    return {
        {u"id"_s, id},
        {u"text"_s, withoutMnemonic(properties.value(u"label"_s).toString())},
        {u"enabled"_s, properties.value(u"enabled"_s, true).toBool()},
        {u"checked"_s, !properties.value(u"toggle-type"_s).toString().isEmpty()
                           && properties.value(u"toggle-state"_s).toInt() == 1},
        {u"submenu"_s, properties.value(u"children-display"_s).toString() == "submenu"_L1},
        {u"separator"_s, properties.value(u"type"_s).toString() == "separator"_L1},
    };
}

// (ia{sv}av): id, properties and children.
QVariantList readChildren(const QDBusArgument &layout)
{
    QVariantList entries;
    int id = 0;
    QVariantMap properties;
    layout.beginStructure();
    layout >> id >> properties;
    layout.beginArray();
    while (!layout.atEnd()) {
        QDBusVariant child;
        layout >> child;
        const QVariantMap entry = readEntry(child.variant().value<QDBusArgument>());
        if (entry.isEmpty())
            continue;
        // Hidden entries can leave separators with nothing to separate.
        if (entry[u"separator"_s].toBool()
            && (entries.isEmpty() || entries.constLast().toMap()[u"separator"_s].toBool()))
            continue;
        entries << entry;
    }
    layout.endArray();
    layout.endStructure();
    if (!entries.isEmpty() && entries.constLast().toMap()[u"separator"_s].toBool())
        entries.removeLast();
    return entries;
}
}

DBusMenu::DBusMenu(QObject *parent) : QObject(parent)
{
    m_watcher.setConnection(QDBusConnection::sessionBus());
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        // Nobody is left to tell.
        listen(false);
        m_levels.clear();
        setEntries({});
        emit gone();
    });
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(20ms);
    connect(&m_refreshTimer, &QTimer::timeout, this, &DBusMenu::fetch);
}

DBusMenu::~DBusMenu()
{
    close();
}

void DBusMenu::listen(bool on)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    for (const QString &signal : {u"LayoutUpdated"_s, u"ItemsPropertiesUpdated"_s}) {
        if (on)
            bus.connect(m_service, m_path, Interface, signal, &m_refreshTimer, SLOT(start()));
        else
            bus.disconnect(m_service, m_path, Interface, signal, &m_refreshTimer, SLOT(start()));
    }
    m_watcher.setWatchedServices(on ? QStringList{m_service} : QStringList());
}

void DBusMenu::open(const QString &service, const QString &path)
{
    close();
    m_service = service;
    m_path = path;
    listen(true);
    m_levels = {0};
    show();
}

void DBusMenu::close()
{
    if (m_levels.isEmpty())
        return;
    while (!m_levels.isEmpty())
        sendEvent(m_levels.takeLast(), u"closed"_s);
    listen(false);
    m_refreshTimer.stop();
    setEntries({});
}

void DBusMenu::enter(int id)
{
    if (m_levels.isEmpty())
        return;
    m_levels << id;
    show();
}

void DBusMenu::back()
{
    if (!inSubmenu())
        return;
    sendEvent(m_levels.takeLast(), u"closed"_s);
    setEntries({});
    fetch();
}

void DBusMenu::trigger(int id)
{
    sendEvent(id, u"clicked"_s);
}

QDBusMessage DBusMenu::call(const QString &method, const QVariantList &arguments) const
{
    QDBusMessage message = QDBusMessage::createMethodCall(m_service, m_path, Interface, method);
    message.setArguments(arguments);
    return message;
}

void DBusMenu::sendEvent(int id, const QString &event)
{
    const auto time = quint32(QDateTime::currentSecsSinceEpoch());
    QDBusConnection::sessionBus().asyncCall(
        call(u"Event"_s, {id, event, QVariant::fromValue(QDBusVariant(0)), time}));
}

void DBusMenu::show()
{
    setEntries({});
    const int id = m_levels.constLast();
    // Many programs fill the menu only now. Not all answer, so do not wait.
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(u"AboutToShow"_s, {id})), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (!reply.isError() && reply.value() && !m_levels.isEmpty() && m_levels.constLast() == id)
            fetch();
    });
    sendEvent(id, u"opened"_s);
    fetch();
}

void DBusMenu::fetch()
{
    const int request = ++m_request;
    if (m_levels.isEmpty())
        return;
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(call(u"GetLayout"_s, {m_levels.constLast(), 1, QStringList()})), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, request, watcher] {
        watcher->deleteLater();
        if (request != m_request)
            return;
        const QDBusMessage reply = watcher->reply();
        if (reply.type() == QDBusMessage::ReplyMessage && reply.signature() == "u(ia{sv}av)"_L1)
            setEntries(readChildren(reply.arguments().at(1).value<QDBusArgument>()));
        else
            back(); // the submenu is gone
    });
}

void DBusMenu::setEntries(const QVariantList &entries)
{
    m_entries = entries;
    emit entriesChanged();
}
