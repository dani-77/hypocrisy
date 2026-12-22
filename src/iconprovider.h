#pragma once

#include <QQuickImageProvider>

// Theme icons for QML, as image://icon/NAME. NAME can also be a file path.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();

    // HYPOCRISY_ICON_THEME, or the one GTK uses.
    static void chooseTheme();

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};
