#include "compositor.h"

#include "layershell.h"

#include <QGuiApplication>

#include <xcb/xfixes.h>

#include <cstdlib>

Compositor::Compositor(QObject *parent) : QObject(parent)
{
    // Wayland always has one.
    m_running = LayerShell::active();
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11)
        return;
    m_connection = x11->connection();

    // Qt does not support a second X screen, and neither do the other parts.
    static constexpr char name[] = "_NET_WM_CM_S0";
    if (auto *atom = xcb_intern_atom_reply(
            m_connection, xcb_intern_atom(m_connection, false, sizeof name - 1, name), nullptr)) {
        m_selection = atom->atom;
        std::free(atom);
    }

    const xcb_query_extension_reply_t *xfixes = xcb_get_extension_data(m_connection, &xcb_xfixes_id);
    if (xfixes && xfixes->present) {
        std::free(xcb_xfixes_query_version_reply(
            m_connection, xcb_xfixes_query_version(m_connection, 5, 0), nullptr));
        m_selectionEvent = xfixes->first_event + XCB_XFIXES_SELECTION_NOTIFY;
        const xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(m_connection)).data->root;
        xcb_xfixes_select_selection_input(m_connection, root, m_selection,
                                          XCB_XFIXES_SELECTION_EVENT_MASK_SET_SELECTION_OWNER
                                              | XCB_XFIXES_SELECTION_EVENT_MASK_SELECTION_WINDOW_DESTROY
                                              | XCB_XFIXES_SELECTION_EVENT_MASK_SELECTION_CLIENT_CLOSE);
        qGuiApp->installNativeEventFilter(this);
    }
    refresh();
}

Compositor::~Compositor()
{
    if (qGuiApp)
        qGuiApp->removeNativeEventFilter(this);
}

bool Compositor::nativeEventFilter(const QByteArray &type, void *message, qintptr *)
{
    if (type != "xcb_generic_event_t")
        return false;
    const auto *event = static_cast<const xcb_generic_event_t *>(message);
    if ((event->response_type & 0x7f) == m_selectionEvent
        && reinterpret_cast<const xcb_xfixes_selection_notify_event_t *>(event)->selection == m_selection)
        QMetaObject::invokeMethod(this, &Compositor::refresh, Qt::QueuedConnection);
    return false;
}

void Compositor::refresh()
{
    auto *owner = xcb_get_selection_owner_reply(
        m_connection, xcb_get_selection_owner(m_connection, m_selection), nullptr);
    const bool running = owner && owner->owner != XCB_WINDOW_NONE;
    std::free(owner);
    if (running == m_running)
        return;
    m_running = running;
    emit runningChanged();
}
