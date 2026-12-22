#pragma once

#include <QImage>
#include <QList>
#include <QRect>

// The X root window: its layout, and setting its background.
namespace RootPixmap {

struct Layout {
    QSize size;
    QList<QRect> monitors; // in real pixels, never empty when size is valid

    bool operator==(const Layout &) const = default;
};

Layout layout();
// Returns an error message, empty on success.
QString set(const QImage &image);

}
