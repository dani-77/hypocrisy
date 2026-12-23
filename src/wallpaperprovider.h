#pragma once

#include <QQuickImageProvider>

// The wallpaper at the size of a monitor, for the background window of Wayland:
// image://wallpaper/WIDTH/PATH, or without a path for the backdrop. WIDTH is the
// monitor's in scaled pixels, to size the logo.
class WallpaperProvider : public QQuickImageProvider
{
public:
    WallpaperProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
