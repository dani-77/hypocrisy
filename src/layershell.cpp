#include "layershell.h"

#include <QGuiApplication>

#include <LayerShellQt/Window>

using Layer = LayerShellQt::Window;

bool LayerShell::active()
{
    return QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
}

void LayerShell::panel(QWindow *window, int sideGap, int topGap)
{
    if (!active() || !window)
        return;
    Layer *layer = Layer::get(window);
    layer->setScope(QStringLiteral("hypocrisy-bar"));
    layer->setLayer(Layer::LayerTop);
    layer->setAnchors({Layer::AnchorTop, Layer::AnchorLeft, Layer::AnchorRight});
    layer->setMargins({sideGap, topGap, sideGap, 0});
    // The compositor adds the margin.
    layer->setExclusiveZone(window->height());
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
}

void LayerShell::background(QWindow *window)
{
    if (!active() || !window)
        return;
    Layer *layer = Layer::get(window);
    layer->setScope(QStringLiteral("hypocrisy-wallpaper"));
    layer->setLayer(Layer::LayerBackground);
    layer->setAnchors({Layer::AnchorTop, Layer::AnchorBottom, Layer::AnchorLeft, Layer::AnchorRight});
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
}

void LayerShell::cover(QWindow *window)
{
    if (!active() || !window)
        return;
    Layer *layer = Layer::get(window);
    layer->setScope(QStringLiteral("hypocrisy-menu"));
    layer->setLayer(Layer::LayerOverlay);
    layer->setAnchors({Layer::AnchorTop, Layer::AnchorBottom, Layer::AnchorLeft, Layer::AnchorRight});
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityExclusive);
}

void LayerShell::place(QWindow *window, int x, int y)
{
    if (!active() || !window)
        return;
    Layer *layer = Layer::get(window);
    layer->setScope(QStringLiteral("hypocrisy-overlay"));
    layer->setLayer(Layer::LayerOverlay);
    layer->setAnchors({Layer::AnchorTop, Layer::AnchorLeft});
    layer->setMargins({x, y, 0, 0});
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
}
