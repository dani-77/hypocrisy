#pragma once

#include <QObject>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

// Lets the window manager keep the space of the bar free, where it can.
class Dock : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Whiplash reserves the space of docks. wmd77 has reserve_top instead, and
    // tiles docks as ordinary windows.
    Q_PROPERTY(bool supported READ supported CONSTANT)

public:
    using QObject::QObject;

    bool supported() const { return qEnvironmentVariable("XDG_CURRENT_DESKTOP") == QLatin1String("whiplash"); }
    // Makes the window a dock at the top of its screen, with nothing above or
    // beside it. The first time has to be before the window is shown.
    Q_INVOKABLE void reserve(QWindow *window);
};
