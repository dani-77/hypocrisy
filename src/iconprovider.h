#pragma once

#include <QQuickImageProvider>

// Theme icons for QML, as image://icon/NAME. NAME can also be a file path.
// Anything after a ? is ignored: it makes QML ask again.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();

    // The one in the settings, or the one GTK uses.
    static void chooseTheme();

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};
