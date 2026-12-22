#include "dock.h"

#include <QGuiApplication>
#include <QScreen>

#include <xcb/xcb.h>

#include <cstdlib>
#include <cstring>

namespace {
xcb_atom_t atom(xcb_connection_t *connection, const char *name)
{
    auto *reply = xcb_intern_atom_reply(connection, xcb_intern_atom(connection, false, std::strlen(name), name), nullptr);
    const xcb_atom_t result = reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
    std::free(reply);
    return result;
}
}

void Dock::reserve(QWindow *window)
{
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !window || !window->screen())
        return;
    xcb_connection_t *connection = x11->connection();
    static const xcb_atom_t windowType = atom(connection, "_NET_WM_WINDOW_TYPE");
    static const xcb_atom_t dock = atom(connection, "_NET_WM_WINDOW_TYPE_DOCK");
    static const xcb_atom_t strut = atom(connection, "_NET_WM_STRUT_PARTIAL");

    // In pixels from the edges of the whole display. Qt scales what is inside
    // a screen, not where the screen starts.
    const QRect screen = window->screen()->geometry();
    const qreal scale = window->screen()->devicePixelRatio();
    const int bottom = screen.y() + qRound((window->y() - screen.y() + window->height()) * scale);
    const int right = screen.x() + qRound(screen.width() * scale) - 1;
    // Left, right, top and bottom, then where each starts and ends.
    const quint32 values[12] = {0, 0, quint32(qMax(0, bottom)), 0, 0, 0, 0, 0,
                                quint32(qMax(0, screen.x())), quint32(qMax(0, right)), 0, 0};

    const auto id = xcb_window_t(window->winId());
    xcb_change_property(connection, XCB_PROP_MODE_REPLACE, id, windowType, XCB_ATOM_ATOM, 32, 1, &dock);
    xcb_change_property(connection, XCB_PROP_MODE_REPLACE, id, strut, XCB_ATOM_CARDINAL, 32, 12, values);
    xcb_flush(connection);
}
