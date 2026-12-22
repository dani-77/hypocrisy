#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QtQml/qqmlregistration.h>

// Lock, suspend, reboot, poweroff and logout.
class Session : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // Ignored while an earlier action is still running.
    Q_INVOKABLE void run(const QString &action);

signals:
    void failed(const QString &action, const QString &message);

private:
    QPointer<QProcess> m_process;
};
