#include "trayitem.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDirIterator>
#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QtEndian>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
const QString Interface = u"org.kde.StatusNotifierItem"_s;

QHash<int, QIcon> icons;

// a(iiay): width, height and ARGB in network byte order.
QIcon readPixmaps(const QVariant &value)
{
    QIcon icon;
    if (!value.canConvert<QDBusArgument>())
        return icon;
    const auto argument = value.value<QDBusArgument>();
    if (argument.currentType() != QDBusArgument::ArrayType)
        return icon;
    argument.beginArray();
    while (!argument.atEnd()) {
        int width = 0;
        int height = 0;
        QByteArray data;
        argument.beginStructure();
        argument >> width >> height >> data;
        argument.endStructure();
        if (width <= 0 || height <= 0 || width > 1024 || height > 1024 || data.size() < qsizetype(width) * height * 4)
            continue;
        QImage image(width, height, QImage::Format_ARGB32);
        for (int y = 0; y < height; ++y)
            qFromBigEndian<quint32>(data.constData() + qsizetype(y) * width * 4, width, image.scanLine(y));
        icon.addPixmap(QPixmap::fromImage(image));
    }
    argument.endArray();
    return icon;
}

// A program can bring its own icons, loose or laid out as a theme.
QIcon findIn(const QString &directory, const QString &name)
{
    QIcon icon;
    if (directory.isEmpty())
        return icon;
    QDirIterator files(directory, {name + ".svg"_L1, name + ".png"_L1, name + ".xpm"_L1}, QDir::Files,
                       QDirIterator::Subdirectories);
    while (files.hasNext())
        icon.addFile(files.next());
    return icon;
}

QIcon findIcon(const DBusProperties &properties, const QString &kind)
{
    const QString name = properties.value(kind + "Name"_L1).toString();
    if (name.startsWith(u'/')) {
        if (const QIcon icon(name); !icon.availableSizes().isEmpty() || name.endsWith(".svg"_L1))
            return icon;
    } else if (!name.isEmpty()) {
        if (QIcon::hasThemeIcon(name))
            return QIcon::fromTheme(name);
        if (const QIcon icon = findIn(properties.value(u"IconThemePath"_s).toString(), name); !icon.isNull())
            return icon;
    }
    return readPixmaps(properties.value(kind + "Pixmap"_L1));
}

// A small mark over the icon, such as a count of unread messages.
QIcon withOverlay(const QIcon &icon, const QIcon &overlay)
{
    QPixmap pixmap = icon.pixmap(QSize(64, 64), 1.0);
    if (pixmap.isNull())
        return icon;
    QPainter painter(&pixmap);
    const QSize half = pixmap.size() / 2;
    overlay.paint(&painter, QRect(QPoint(half.width(), half.height()), half));
    painter.end();
    return pixmap;
}
}

TrayItem::TrayItem(const QString &service, const QString &path, QObject *parent)
    : QObject(parent), m_service(service), m_path(path),
      m_properties(QDBusConnection::sessionBus(), service, Interface)
{
    static int lastId = 0;
    m_id = ++lastId;

    // Changes are announced without the new value, often several at once.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(20ms);
    connect(&m_refreshTimer, &QTimer::timeout, &m_properties, &DBusProperties::refresh);
    for (const char *signal : {"NewTitle", "NewIcon", "NewAttentionIcon", "NewOverlayIcon", "NewToolTip", "NewStatus",
                               "NewMenu", "NewIconThemePath"}) {
        QDBusConnection::sessionBus().connect(service, path, Interface, QLatin1String(signal), &m_refreshTimer,
                                              SLOT(start()));
    }
    connect(&m_properties, &DBusProperties::changed, this, &TrayItem::update);
    m_properties.setPath(path);
}

TrayItem::~TrayItem()
{
    icons.remove(m_id);
}

void TrayItem::update()
{
    // Its service is gone: SystemTray removes it.
    if (m_properties.values().isEmpty())
        return;
    QIcon icon;
    if (m_properties.value(u"Status"_s).toString() == "NeedsAttention"_L1)
        icon = findIcon(m_properties, u"AttentionIcon"_s);
    if (icon.isNull())
        icon = findIcon(m_properties, u"Icon"_s);
    if (icon.isNull())
        icon = QIcon::fromTheme(u"application-x-executable"_s);
    if (const QIcon overlay = findIcon(m_properties, u"OverlayIcon"_s); !overlay.isNull())
        icon = withOverlay(icon, overlay);
    icons.insert(m_id, icon);
    ++m_revision;
    emit changed();
    if (!m_ready) {
        m_ready = true;
        emit readyChanged();
    }
}

QString TrayItem::title() const
{
    // (sa(iiay)ss): icon name, icon, title and text.
    const QVariant value = m_properties.value(u"ToolTip"_s);
    if (value.canConvert<QDBusArgument>()) {
        const auto argument = value.value<QDBusArgument>();
        if (argument.currentType() == QDBusArgument::StructureType) {
            QString icon;
            QString title;
            argument.beginStructure();
            argument >> icon;
            argument.beginArray();
            while (!argument.atEnd()) {
                int width, height;
                QByteArray data;
                argument.beginStructure();
                argument >> width >> height >> data;
                argument.endStructure();
            }
            argument.endArray();
            argument >> title;
            argument.endStructure();
            if (!title.isEmpty())
                return title.simplified();
        }
    }
    const QString title = m_properties.value(u"Title"_s).toString().simplified();
    return title.isEmpty() ? m_properties.value(u"Id"_s).toString() : title;
}

QUrl TrayItem::icon() const
{
    return QUrl(u"image://tray/%1/%2"_s.arg(m_id).arg(m_revision));
}

QString TrayItem::menuPath() const
{
    const QString path = m_properties.objectPath(u"Menu"_s);
    // Some programs without a menu say so with one of these.
    return path == "/"_L1 || path == "/NO_DBUSMENU"_L1 ? QString() : path;
}

QDBusMessage TrayItem::call(const QString &method, const QVariantList &arguments) const
{
    QDBusMessage message = QDBusMessage::createMethodCall(m_service, m_path, Interface, method);
    message.setArguments(arguments);
    return message;
}

void TrayItem::activate(int x, int y)
{
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(u"Activate"_s, {x, y})), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusError::ErrorType error = watcher->error().type();
        if (error == QDBusError::UnknownMethod || error == QDBusError::UnknownInterface)
            emit menuWanted();
    });
}

void TrayItem::secondaryActivate(int x, int y)
{
    QDBusConnection::sessionBus().asyncCall(call(u"SecondaryActivate"_s, {x, y}));
}

void TrayItem::contextMenu(int x, int y)
{
    QDBusConnection::sessionBus().asyncCall(call(u"ContextMenu"_s, {x, y}));
}

void TrayItem::scroll(int delta, bool horizontal)
{
    QDBusConnection::sessionBus().asyncCall(call(u"Scroll"_s, {delta, horizontal ? u"horizontal"_s : u"vertical"_s}));
}

QPixmap TrayIconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QSize wanted = requestedSize.isValid() ? requestedSize : QSize(36, 36);
    const QPixmap pixmap = icons.value(id.section(u'/', 0, 0).toInt()).pixmap(wanted, 1.0);
    if (size)
        *size = pixmap.size();
    return pixmap;
}
