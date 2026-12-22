#pragma once

#include <QObject>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

// Sends every click to a popup, so that it can close when one is outside it.
class PopupGrab : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    Q_INVOKABLE bool take(QWindow *window) { return window && window->setMouseGrabEnabled(true); }
    Q_INVOKABLE void release(QWindow *window)
    {
        if (window)
            window->setMouseGrabEnabled(false);
    }
};
