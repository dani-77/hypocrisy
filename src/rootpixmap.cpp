#include "rootpixmap.h"

#include <QGuiApplication>
#include <xcb/randr.h>
#include <xcb/xcb.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

using namespace Qt::StringLiterals;

namespace {
struct Free {
    void operator()(void *pointer) const { std::free(pointer); }
};
template<typename T>
using Reply = std::unique_ptr<T, Free>;

struct Disconnect {
    void operator()(xcb_connection_t *connection) const { xcb_disconnect(connection); }
};
using Connection = std::unique_ptr<xcb_connection_t, Disconnect>;

struct Server {
    Connection connection;
    xcb_screen_t *screen = nullptr;

    Server()
    {
        int number = 0;
        connection.reset(xcb_connect(nullptr, &number));
        if (xcb_connection_has_error(connection.get()))
            return;
        auto screens = xcb_setup_roots_iterator(xcb_get_setup(connection.get()));
        for (; number > 0 && screens.rem > 1; --number)
            xcb_screen_next(&screens);
        screen = screens.data;
    }
};

xcb_atom_t atom(xcb_connection_t *c, const char *name)
{
    Reply<xcb_intern_atom_reply_t> reply(
        xcb_intern_atom_reply(c, xcb_intern_atom(c, false, std::strlen(name), name), nullptr));
    return reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
}

xcb_pixmap_t pixmapProperty(xcb_connection_t *c, xcb_window_t root, xcb_atom_t property)
{
    Reply<xcb_get_property_reply_t> reply(xcb_get_property_reply(
        c, xcb_get_property(c, false, root, property, XCB_ATOM_PIXMAP, 0, 1), nullptr));
    if (!reply || reply->type != XCB_ATOM_PIXMAP || reply->format != 32 || reply->value_len != 1)
        return XCB_PIXMAP_NONE;
    return *static_cast<const xcb_pixmap_t *>(xcb_get_property_value(reply.get()));
}
}

RootPixmap::Layout RootPixmap::layout()
{
    // Not the root window of Xwayland.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        return {};
    const Server display;
    if (!display.screen)
        return {};
    xcb_connection_t *c = display.connection.get();
    Layout layout;
    Reply<xcb_get_geometry_reply_t> geometry(
        xcb_get_geometry_reply(c, xcb_get_geometry(c, display.screen->root), nullptr));
    if (!geometry)
        return {};
    layout.size = QSize(geometry->width, geometry->height);

    Reply<xcb_randr_get_monitors_reply_t> monitors;
    const auto *randr = xcb_get_extension_data(c, &xcb_randr_id);
    if (randr && randr->present) {
        monitors.reset(xcb_randr_get_monitors_reply(
            c, xcb_randr_get_monitors(c, display.screen->root, true), nullptr));
    }
    if (monitors) {
        for (auto it = xcb_randr_get_monitors_monitors_iterator(monitors.get()); it.rem;
             xcb_randr_monitor_info_next(&it)) {
            const QRect monitor(it.data->x, it.data->y, it.data->width, it.data->height);
            if (!monitor.isEmpty() && !layout.monitors.contains(monitor))
                layout.monitors << monitor;
        }
    }
    if (layout.monitors.isEmpty())
        layout.monitors << QRect(QPoint(0, 0), layout.size);
    return layout;
}

QString RootPixmap::set(const QImage &source)
{
    // Its own connection, because the pixmap has to outlive its client.
    const Server display;
    if (!display.screen)
        return u"Cannot connect to the X server"_s;
    xcb_connection_t *c = display.connection.get();
    xcb_screen_t *screen = display.screen;
    if (screen->root_depth != 24 || xcb_get_setup(c)->image_byte_order != XCB_IMAGE_ORDER_LSB_FIRST)
        return u"Only 24-bit little-endian X screens are supported"_s;

    const QImage image = source.convertToFormat(QImage::Format_RGB32);
    const xcb_window_t root = screen->root;
    const xcb_pixmap_t pixmap = xcb_generate_id(c);
    Reply<xcb_generic_error_t> error(xcb_request_check(
        c, xcb_create_pixmap_checked(c, 24, pixmap, root, image.width(), image.height())));
    if (error)
        return u"The X server has no memory for the wallpaper"_s;
    const xcb_gcontext_t gc = xcb_generate_id(c);
    xcb_create_gc(c, gc, pixmap, 0, nullptr);

    // Send it in strips that fit in one request.
    const quint32 stride = image.bytesPerLine();
    const quint32 room = xcb_get_maximum_request_length(c) * 4u - sizeof(xcb_put_image_request_t) - 4;
    const int rows = std::max(1u, std::min(room, 1u << 20) / stride);
    for (int y = 0; y < image.height(); y += rows) {
        const int height = std::min(rows, image.height() - y);
        xcb_put_image(c, XCB_IMAGE_FORMAT_Z_PIXMAP, pixmap, gc, image.width(), height, 0, y, 0, 24,
                      stride * height, image.constScanLine(y));
    }
    xcb_free_gc(c, gc);

    const xcb_atom_t rootPixmap = atom(c, "_XROOTPMAP_ID");
    const xcb_atom_t setrootPixmap = atom(c, "ESETROOT_PMAP_ID");
    xcb_grab_server(c);
    // The convention for retained wallpapers: both properties name the same
    // pixmap, and killing its long gone client frees it.
    const xcb_pixmap_t previous = pixmapProperty(c, root, rootPixmap);
    if (previous != XCB_PIXMAP_NONE && previous == pixmapProperty(c, root, setrootPixmap))
        xcb_kill_client(c, previous);
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, root, rootPixmap, XCB_ATOM_PIXMAP, 32, 1, &pixmap);
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, root, setrootPixmap, XCB_ATOM_PIXMAP, 32, 1, &pixmap);
    xcb_change_window_attributes(c, root, XCB_CW_BACK_PIXMAP, &pixmap);
    xcb_clear_area(c, false, root, 0, 0, 0, 0);
    xcb_set_close_down_mode(c, XCB_CLOSE_DOWN_RETAIN_PERMANENT);
    xcb_ungrab_server(c);

    // Wait until the server has done it all.
    Reply<xcb_get_input_focus_reply_t> sync(xcb_get_input_focus_reply(c, xcb_get_input_focus(c), nullptr));
    return sync ? QString() : u"Lost the connection to the X server"_s;
}
