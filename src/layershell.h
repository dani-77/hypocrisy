#pragma once

#include <QObject>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

// Places windows on Wayland, where they cannot choose their own position.
// Everything here has to run before the window is shown for the first time.
class LayerShell : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // False on X11.
    Q_PROPERTY(bool active READ active CONSTANT)

public:
    using QObject::QObject;

    static bool active();
    // Along the top of the screen, with its space kept free.
    Q_INVOKABLE void panel(QWindow *window, int sideGap, int topGap);
    // Behind everything, over the whole screen.
    Q_INVOKABLE void background(QWindow *window);
    // Over the whole screen, taking the keyboard.
    Q_INVOKABLE void cover(QWindow *window);
    // At a position in the screen, over other windows. Can also move it later.
    Q_INVOKABLE void place(QWindow *window, int x, int y);
};
