#pragma once

#include <QAbstractNativeEventFilter>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <xcb/xcb.h>

class ExtWorkspaces;

// Virtual desktops: on X11, as the window manager publishes them on the root
// window. On Wayland, from ExtWorkspaces, which does not count the windows.
class Workspaces : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int count READ count NOTIFY changed)
    // -1 when unknown.
    Q_PROPERTY(int current READ current NOTIFY changed)
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    // One entry per desktop, or empty if the window manager does not set them.
    Q_PROPERTY(QList<int> windowCounts READ windowCounts NOTIFY changed)
    Q_PROPERTY(QList<int> urgent READ urgent NOTIFY changed)

public:
    explicit Workspaces(QObject *parent = nullptr);
    ~Workspaces() override;

    int count() const { return m_count; }
    int current() const { return m_current; }
    QStringList names() const { return m_names; }
    QList<int> windowCounts() const { return m_windowCounts; }
    QList<int> urgent() const { return m_urgent; }

    Q_INVOKABLE void select(int index);

    bool nativeEventFilter(const QByteArray &type, void *message, qintptr *result) override;

signals:
    void changed();

private:
    enum Atom { NumberOfDesktops, CurrentDesktop, DesktopNames, WindowCounts, Urgent, Utf8String, AtomCount };

    void refresh();
    void refreshWayland();
    QList<quint32> cardinals(Atom atom, quint32 length) const;
    QStringList readNames() const;
    QList<int> perDesktop(Atom atom, int count) const;

    ExtWorkspaces *m_wayland = nullptr;
    xcb_connection_t *m_connection = nullptr;
    xcb_window_t m_root = XCB_WINDOW_NONE;
    xcb_atom_t m_atoms[AtomCount] = {};
    bool m_refreshPending = false;

    int m_count = 0;
    int m_current = -1;
    QStringList m_names;
    QList<int> m_windowCounts;
    QList<int> m_urgent;
};
