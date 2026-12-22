#pragma once

#include <QLocalServer>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// Commands sent to the running shell: `hypocrisy TARGET ACTION [ARGUMENT]`.
class Ipc : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    static Ipc *create(QQmlEngine *, QJSEngine *);

    // Client side: returns the exit code.
    static int send(const QStringList &command);
    static QString usage();

    // No default argument: QML would build its own instead of calling create().
    explicit Ipc(QObject *parent);
    // False when another instance serves this display.
    bool listen();

signals:
    void received(const QString &target, const QString &action, const QString &argument);

private:
    void accept();

    static Ipc *s_instance;
    QLocalServer m_server;
};
