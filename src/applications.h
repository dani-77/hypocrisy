#pragma once

#include "desktopentry.h"

#include <QFileSystemWatcher>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Installed applications, for the launcher.
class Applications : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Applications(QObject *parent = nullptr);

    // Matches as { id, name, comment, icon, rank }, the best first. Rank 0 starts
    // with the query, and 3 only has it in the description or the keywords.
    Q_INVOKABLE QVariantList search(const QString &query) const;
    Q_INVOKABLE void launch(const QString &id);
    Q_INVOKABLE void runInTerminal(const QStringList &command, const QString &directory = {});

signals:
    // Applications were installed or removed.
    void changed();

private:
    void load();
    static QStringList terminal();
    static void start(const QStringList &command, const QString &directory);

    QList<DesktopEntry> m_entries;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
};
