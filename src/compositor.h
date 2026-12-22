#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QtQml/qqmlregistration.h>

#include <xcb/xcb.h>

// Whether a compositing manager is running. Without one, X11 paints the
// transparent parts of a window black.
class Compositor : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    explicit Compositor(QObject *parent = nullptr);
    ~Compositor() override;

    bool running() const { return m_running; }
    bool nativeEventFilter(const QByteArray &type, void *message, qintptr *result) override;

signals:
    void runningChanged();

private:
    void refresh();

    xcb_connection_t *m_connection = nullptr;
    // Owned by the compositing manager for as long as it runs.
    xcb_atom_t m_selection = XCB_ATOM_NONE;
    int m_selectionEvent = -1;
    bool m_running = false;
};
