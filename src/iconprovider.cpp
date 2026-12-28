#include "iconprovider.h"

#include "settings.h"

#include <QFileInfo>
#include <QIcon>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

IconProvider::IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

void IconProvider::chooseTheme()
{
    static const QString original = QIcon::themeName();
    static const QStringList fallbacks = QIcon::fallbackSearchPaths();
    QString theme = Settings::instance()->value(u"appearance/iconTheme"_s).toString();
    if (theme.isEmpty()) {
        const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        theme = QSettings(config + "/gtk-3.0/settings.ini"_L1, QSettings::IniFormat)
                    .value("Settings/gtk-icon-theme-name").toString();
    }
    if (theme.isEmpty())
        theme = original;
    if (theme != QIcon::themeName())
        QIcon::setThemeName(theme);
    // Old programs still install their icon here.
    QIcon::setFallbackSearchPaths(QStringList(fallbacks) << u"/usr/share/pixmaps"_s
#ifdef __FreeBSD__
                                                                    << u"/usr/local/share/pixmaps"_s
#endif
    );
}

QPixmap IconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString name = QUrl::fromPercentEncoding(id.section(u'?', 0, 0).toUtf8());
    const QSize wanted = requestedSize.isValid() ? requestedSize : QSize(48, 48);
    QIcon icon;
    if (name.startsWith(u'/')) {
        icon = QIcon(name);
    } else {
        icon = QIcon::fromTheme(name);
        // Some entries say "name.png", which is not a theme name.
        if (icon.isNull())
            icon = QIcon::fromTheme(QFileInfo(name).completeBaseName());
    }
    QPixmap pixmap = icon.pixmap(wanted);
    if (pixmap.isNull())
        pixmap = QIcon::fromTheme(u"application-x-executable"_s).pixmap(wanted);
    if (pixmap.isNull()) {
        // An empty image instead of a warning for each one.
        pixmap = QPixmap(wanted);
        pixmap.fill(Qt::transparent);
    }
    if (size)
        *size = pixmap.size();
    return pixmap;
}
