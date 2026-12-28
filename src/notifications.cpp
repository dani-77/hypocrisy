#include "notifications.h"

#include "notificationtext.h"
#include "settings.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
const QString Service = u"org.freedesktop.Notifications"_s;
constexpr int Tick = 200;
constexpr int MaxItems = 50;
constexpr int PictureSize = 96;

QHash<uint, QPixmap> pictures;

QString doNotDisturbPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/hypocrisy/do-not-disturb"_L1;
}

// (iiibiiay): width, height, bytes per line, alpha, bits per sample, channels
// and the pixels.
QPixmap readPicture(const QVariant &value)
{
    if (!value.canConvert<QDBusArgument>())
        return {};
    const auto argument = value.value<QDBusArgument>();
    if (argument.currentSignature() != "(iiibiiay)"_L1)
        return {};
    int width, height, stride, bits, channels;
    bool alpha;
    QByteArray data;
    argument.beginStructure();
    argument >> width >> height >> stride >> alpha >> bits >> channels >> data;
    argument.endStructure();
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096 || bits != 8 || channels != (alpha ? 4 : 3)
        || stride < width * channels || data.size() < qsizetype(height - 1) * stride + width * channels)
        return {};
    // The last line can be shorter than the others, so not all at once.
    QImage image(width, height, alpha ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
    for (int y = 0; y < height; ++y)
        std::copy_n(data.constData() + qsizetype(y) * stride, width * channels, reinterpret_cast<char *>(image.scanLine(y)));
    if (width > PictureSize || height > PictureSize)
        image = image.scaled(PictureSize, PictureSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return QPixmap::fromImage(image);
}

// An icon name, a path or a file URL.
QString iconSource(const QString &icon)
{
    if (icon.isEmpty())
        return {};
    const QString name = icon.startsWith("file:"_L1) ? QUrl(icon).toLocalFile() : icon;
    return "image://icon/"_L1 + QString::fromLatin1(QUrl::toPercentEncoding(name));
}
}

Notifications::Notifications(QObject *parent) : QObject(parent), m_doNotDisturb(QFile::exists(doNotDisturbPath()))
{
    m_timer.setInterval(Tick);
    connect(&m_timer, &QTimer::timeout, this, &Notifications::tick);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()
        || !bus.registerObject(u"/org/freedesktop/Notifications"_s, this, QDBusConnection::ExportScriptableContents)) {
        qWarning("No notifications: cannot use the session bus");
        return;
    }
    connect(bus.interface(), &QDBusConnectionInterface::serviceRegistered, this, [this](const QString &name) {
        if (name == Service)
            setActive(true);
    });
    connect(bus.interface(), &QDBusConnectionInterface::serviceUnregistered, this, [this](const QString &name) {
        if (name == Service)
            setActive(false);
    });
    connect(Settings::instance(), &Settings::changed, this, &Notifications::applySettings);
    applySettings();
}

void Notifications::applySettings()
{
    limit();
    emit changed();
    const bool enabled = Settings::instance()->value(u"notifications/enabled"_s).toBool();
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!enabled) {
        // Or out of the queue for it.
        bus.interface()->unregisterService(Service);
        setActive(false);
        hideBanners([](const Item &) { return true; });
        return;
    }
    const auto reply = bus.interface()->registerService(Service, QDBusConnectionInterface::QueueService,
                                                        QDBusConnectionInterface::AllowReplacement);
    if (reply.value() == QDBusConnectionInterface::ServiceRegistered)
        setActive(true);
    else
        qInfo("Another program shows the notifications; waiting for it to quit");
}

void Notifications::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
}

QVariantMap Notifications::describe(const Item &item)
{
    QVariantList actions;
    for (qsizetype i = 0; i + 1 < item.actions.size(); i += 2) {
        // That one is a click on the notification.
        if (item.actions[i] != "default"_L1 && !item.actions[i + 1].isEmpty())
            actions << QVariantMap{{u"key"_s, item.actions[i]}, {u"label"_s, item.actions[i + 1]}};
    }
    return {{u"id"_s, item.id}, {u"app"_s, item.app}, {u"summary"_s, item.summary}, {u"body"_s, item.body},
            {u"icon"_s, item.icon}, {u"urgent"_s, item.urgent}, {u"actions"_s, actions}, {u"time"_s, item.time}};
}

QVariantList Notifications::history() const
{
    QVariantList list;
    for (const Item &item : m_items) {
        if (!item.transient)
            list << describe(item);
    }
    return list;
}

QVariantList Notifications::banners() const
{
    QVariantList list;
    for (const Item &item : m_items) {
        if (item.banner)
            list << describe(item);
    }
    return list;
}

int Notifications::unread() const
{
    return std::count_if(m_items.cbegin(), m_items.cend(), [](const Item &item) { return item.unread; });
}

void Notifications::setDoNotDisturb(bool on)
{
    if (on == m_doNotDisturb)
        return;
    m_doNotDisturb = on;
    const QString path = doNotDisturbPath();
    if (on) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        if (QFile file(path); !file.open(QIODevice::WriteOnly))
            qWarning("Cannot save %s: %s", qPrintable(path), qPrintable(file.errorString()));
        hideBanners([](const Item &item) { return !item.urgent; });
    } else {
        QFile::remove(path);
    }
    emit doNotDisturbChanged();
}

void Notifications::setReading(bool reading)
{
    if (reading == m_reading)
        return;
    m_reading = reading;
    if (reading) {
        for (Item &item : m_items)
            item.unread = false;
        hideBanners([](const Item &) { return true; });
        emit changed();
    }
    emit readingChanged();
}

void Notifications::setHeld(bool held)
{
    if (held == m_held)
        return;
    m_held = held;
    updateTimer();
    emit heldChanged();
}

qsizetype Notifications::find(uint id) const
{
    const auto found = std::find_if(m_items.cbegin(), m_items.cend(), [id](const Item &item) { return item.id == id; });
    return found == m_items.cend() ? -1 : found - m_items.cbegin();
}

uint Notifications::freeId()
{
    do {
        ++m_lastId;
    } while (m_lastId == 0 || find(m_lastId) >= 0);
    return m_lastId;
}

uint Notifications::Notify(const QString &app, uint replaces, const QString &icon, const QString &summary,
                           const QString &body, const QStringList &actions, const QVariantMap &hints, int timeout)
{
    const auto hint = [&hints](std::initializer_list<QString> names) {
        for (const QString &name : names) {
            if (const QVariant value = hints.value(name); value.isValid())
                return value;
        }
        return QVariant();
    };

    Item item;
    // Scripts replace with a number of their own, that was never here.
    item.id = replaces ? replaces : freeId();
    if (const qsizetype old = find(item.id); old >= 0)
        m_items.removeAt(old);
    item.app = app.simplified().left(100);
    item.summary = notificationText(summary.left(500)).simplified();
    item.body = notificationText(body.left(4000));
    item.actions = actions;
    item.time = QDateTime::currentDateTime();
    item.urgent = hints.value(u"urgency"_s).toUInt() >= 2;
    item.resident = hints.value(u"resident"_s).toBool();
    item.transient = hints.value(u"transient"_s).toBool();

    pictures.remove(item.id);
    QPixmap picture = readPicture(hint({u"image-data"_s, u"image_data"_s}));
    const QString path = hint({u"image-path"_s, u"image_path"_s}).toString();
    if (picture.isNull() && path.isEmpty() && icon.isEmpty())
        picture = readPicture(hints.value(u"icon_data"_s));
    if (!picture.isNull()) {
        pictures.insert(item.id, picture);
        item.icon = u"image://notification/%1/%2"_s.arg(item.id).arg(++m_revision);
    } else {
        item.icon = iconSource(!path.isEmpty() ? path : !icon.isEmpty() ? icon : hints.value(u"desktop-entry"_s).toString());
    }

    if (timeout > 0)
        item.left = std::clamp(timeout, 2000, 60000);
    else if (timeout < 0 && !item.urgent)
        item.left = Settings::instance()->value(u"notifications/seconds"_s).toInt() * 1000;
    item.banner = item.urgent || (!m_doNotDisturb && !m_reading);
    item.unread = !m_reading && !item.transient;
    const uint id = item.id;
    const bool lost = item.transient && !item.banner;
    m_items.prepend(item);
    limit();
    emit changed();
    updateTimer();
    // After the program has its number.
    if (lost)
        QMetaObject::invokeMethod(this, [this, id] { close(id, Expired); }, Qt::QueuedConnection);
    return id;
}

void Notifications::limit()
{
    int extra = -Settings::instance()->value(u"notifications/banners"_s).toInt();
    for (const Item &item : m_items)
        extra += item.banner;
    // The oldest leave first, and the urgent ones after the others.
    for (const bool urgent : {false, true}) {
        for (auto item = m_items.rbegin(); item != m_items.rend() && extra > 0; ++item) {
            if (item->banner && item->urgent == urgent) {
                item->banner = false;
                --extra;
            }
        }
    }
    while (m_items.size() > MaxItems) {
        const uint id = m_items.takeLast().id;
        pictures.remove(id);
        emit NotificationClosed(id, Undefined);
    }
}

void Notifications::hideBanners(const std::function<bool(const Item &)> &which)
{
    QList<uint> gone;
    bool hidden = false;
    for (Item &item : m_items) {
        if (!item.banner || !which(item))
            continue;
        item.banner = false;
        hidden = true;
        if (item.transient)
            gone << item.id;
    }
    for (const uint id : gone)
        close(id, Expired);
    if (hidden)
        emit changed();
    updateTimer();
}

void Notifications::close(uint id, CloseReason reason)
{
    const qsizetype index = find(id);
    if (index < 0)
        return;
    m_items.removeAt(index);
    pictures.remove(id);
    emit changed();
    emit NotificationClosed(id, reason);
    updateTimer();
}

void Notifications::tick()
{
    for (Item &item : m_items) {
        if (item.banner && item.left > 0)
            item.left = std::max(0, item.left - Tick);
    }
    if (std::any_of(m_items.cbegin(), m_items.cend(), [](const Item &item) { return item.banner && item.left == 0; }))
        hideBanners([](const Item &item) { return item.left == 0; });
}

void Notifications::updateTimer()
{
    const bool leaving = std::any_of(m_items.cbegin(), m_items.cend(),
                                     [](const Item &item) { return item.banner && item.left >= 0; });
    if (!leaving || m_held)
        m_timer.stop();
    else if (!m_timer.isActive())
        m_timer.start();
}

void Notifications::dismiss(uint id)
{
    close(id, Dismissed);
}

void Notifications::clear()
{
    const QList<Item> items = std::exchange(m_items, {});
    pictures.clear();
    emit changed();
    for (const Item &item : items)
        emit NotificationClosed(item.id, Dismissed);
    updateTimer();
}

void Notifications::activate(uint id)
{
    const qsizetype index = find(id);
    if (index < 0)
        return;
    const QStringList &actions = m_items[index].actions;
    for (qsizetype i = 0; i < actions.size(); i += 2) {
        if (actions[i] == "default"_L1) {
            invoke(id, u"default"_s);
            return;
        }
    }
    hideBanners([id](const Item &item) { return item.id == id; });
}

void Notifications::invoke(uint id, const QString &action)
{
    const qsizetype index = find(id);
    if (index < 0)
        return;
    const bool resident = m_items[index].resident;
    emit ActionInvoked(id, action);
    if (!resident)
        close(id, Dismissed);
}

void Notifications::CloseNotification(uint id)
{
    close(id, Closed);
}

QStringList Notifications::GetCapabilities() const
{
    return {u"actions"_s, u"body"_s, u"icon-static"_s, u"persistence"_s};
}

QString Notifications::GetServerInformation()
{
    const QString name = u"hypocrisy"_s;
    // Four values, and moc does not take the others as references.
    if (calledFromDBus()) {
        setDelayedReply(true);
        connection().send(message().createReply({name, u"d77"_s, QCoreApplication::applicationVersion(), u"1.2"_s}));
    }
    return name;
}

QPixmap NotificationImageProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    QPixmap pixmap = pictures.value(id.section(u'/', 0, 0).toUInt());
    if (!pixmap.isNull() && requestedSize.isValid())
        pixmap = pixmap.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (size)
        *size = pixmap.size();
    return pixmap;
}
