#include "workspaces.h"

#include "extworkspaces.h"

#include <QGuiApplication>

#include <cstdlib>
#include <cstring>
#include <memory>

namespace {
struct Free {
    void operator()(void *pointer) const { std::free(pointer); }
};
template<typename T>
using Reply = std::unique_ptr<T, Free>;

// More desktops than this is a broken property, not a real setup.
constexpr quint32 MaxDesktops = 256;
}

Workspaces::Workspaces(QObject *parent) : QObject(parent)
{
    if (auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        m_wayland = new ExtWorkspaces(wayland->display(), this);
        connect(m_wayland, &ExtWorkspaces::changed, this, &Workspaces::refreshWayland);
        return;
    }
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11)
        return;
    m_connection = x11->connection();
    m_root = xcb_setup_roots_iterator(xcb_get_setup(m_connection)).data->root;

    static constexpr const char *names[AtomCount] = {
        "_NET_NUMBER_OF_DESKTOPS", "_NET_CURRENT_DESKTOP", "_NET_DESKTOP_NAMES",
        "_D77_WORKSPACE_COUNTS", "_D77_WORKSPACE_URGENT", "UTF8_STRING",
    };
    xcb_intern_atom_cookie_t cookies[AtomCount];
    for (int i = 0; i < AtomCount; ++i)
        cookies[i] = xcb_intern_atom(m_connection, false, std::strlen(names[i]), names[i]);
    for (int i = 0; i < AtomCount; ++i) {
        Reply<xcb_intern_atom_reply_t> reply(xcb_intern_atom_reply(m_connection, cookies[i], nullptr));
        m_atoms[i] = reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
    }

    // The connection is Qt's: add to its root event mask, do not replace it.
    Reply<xcb_get_window_attributes_reply_t> attributes(xcb_get_window_attributes_reply(
        m_connection, xcb_get_window_attributes(m_connection, m_root), nullptr));
    const quint32 mask = (attributes ? attributes->your_event_mask : 0) | XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_change_window_attributes(m_connection, m_root, XCB_CW_EVENT_MASK, &mask);
    xcb_flush(m_connection);

    qGuiApp->installNativeEventFilter(this);
    refresh();
}

Workspaces::~Workspaces()
{
    if (qGuiApp)
        qGuiApp->removeNativeEventFilter(this);
}

bool Workspaces::nativeEventFilter(const QByteArray &type, void *message, qintptr *)
{
    if (type != "xcb_generic_event_t")
        return false;
    const auto *event = static_cast<const xcb_generic_event_t *>(message);
    if ((event->response_type & 0x7f) != XCB_PROPERTY_NOTIFY)
        return false;
    const auto *property = reinterpret_cast<const xcb_property_notify_event_t *>(event);
    if (property->window != m_root || m_refreshPending)
        return false;
    for (int i = 0; i < Utf8String; ++i) {
        if (property->atom == m_atoms[i]) {
            // A switch changes several properties; read them together.
            m_refreshPending = true;
            QMetaObject::invokeMethod(this, &Workspaces::refresh, Qt::QueuedConnection);
            break;
        }
    }
    return false;
}

QList<quint32> Workspaces::cardinals(Atom atom, quint32 length) const
{
    Reply<xcb_get_property_reply_t> reply(xcb_get_property_reply(
        m_connection,
        xcb_get_property(m_connection, false, m_root, m_atoms[atom], XCB_ATOM_CARDINAL, 0, length),
        nullptr));
    if (!reply || reply->type != XCB_ATOM_CARDINAL || reply->format != 32)
        return {};
    const auto *values = static_cast<const quint32 *>(xcb_get_property_value(reply.get()));
    return QList<quint32>(values, values + reply->value_len);
}

QStringList Workspaces::readNames() const
{
    Reply<xcb_get_property_reply_t> reply(xcb_get_property_reply(
        m_connection,
        xcb_get_property(m_connection, false, m_root, m_atoms[DesktopNames], XCB_ATOM_ANY, 0, 4096),
        nullptr));
    if (!reply || reply->format != 8
        || (reply->type != m_atoms[Utf8String] && reply->type != XCB_ATOM_STRING))
        return {};
    const QByteArray data(static_cast<const char *>(xcb_get_property_value(reply.get())),
                          xcb_get_property_value_length(reply.get()));
    const bool utf8 = reply->type == m_atoms[Utf8String];
    QStringList names;
    for (const QByteArray &name : data.split('\0'))
        names << (utf8 ? QString::fromUtf8(name) : QString::fromLatin1(name));
    if (data.endsWith('\0'))
        names.removeLast();
    return names;
}

QList<int> Workspaces::perDesktop(Atom atom, int count) const
{
    const QList<quint32> values = cardinals(atom, count + 1);
    if (values.size() != count)
        return {};
    return QList<int>(values.begin(), values.end());
}

void Workspaces::refresh()
{
    m_refreshPending = false;
    const quint32 count = cardinals(NumberOfDesktops, 1).value(0, 0);
    const quint32 current = cardinals(CurrentDesktop, 1).value(0, UINT32_MAX);

    m_count = count <= MaxDesktops ? int(count) : 0;
    m_current = current < quint32(m_count) ? int(current) : -1;
    m_names = readNames();
    m_windowCounts = perDesktop(WindowCounts, m_count);
    m_urgent = perDesktop(Urgent, m_count);
    emit changed();
}

void Workspaces::refreshWayland()
{
    m_count = 0;
    m_current = -1;
    m_names.clear();
    m_urgent.clear();
    for (const auto *workspace : m_wayland->visible()) {
        if (m_current < 0 && ExtWorkspaces::isActive(*workspace))
            m_current = m_count;
        m_names << workspace->name;
        m_urgent << ExtWorkspaces::isUrgent(*workspace);
        ++m_count;
    }
    m_windowCounts = m_wayland->windowCounts();
    emit changed();
}

void Workspaces::select(int index)
{
    if (m_wayland) {
        if (index != m_current)
            m_wayland->activate(index);
        return;
    }
    if (!m_connection || index < 0 || index >= m_count || index == m_current)
        return;
    xcb_client_message_event_t event = {};
    event.response_type = XCB_CLIENT_MESSAGE;
    event.format = 32;
    event.window = m_root;
    event.type = m_atoms[CurrentDesktop];
    event.data.data32[0] = quint32(index);
    event.data.data32[1] = XCB_CURRENT_TIME;
    xcb_send_event(m_connection, false, m_root,
                   XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT,
                   reinterpret_cast<const char *>(&event));
    xcb_flush(m_connection);
}
