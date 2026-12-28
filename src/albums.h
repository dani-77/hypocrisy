#pragma once

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Albums in the music directory and in cmus's library. An album is a
// directory with music in it.
class Albums : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString directory READ directory NOTIFY directoryChanged)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)

public:
    struct Album {
        QString path;
        QString artist;
        QString name;
    };

    explicit Albums(QObject *parent = nullptr);

    QString directory() const;
    int count() const { return m_albums.size(); }
    bool loading() const { return m_scan.isRunning(); }

    Q_INVOKABLE void reload();
    // As { path, artist, name }.
    Q_INVOKABLE QVariantList search(const QString &query) const;

signals:
    void directoryChanged();
    void changed();

private:
    using Tags = QHash<QString, Album>;
    struct Result {
        QList<Album> albums;
        Tags tags;
    };
    static Result scan(const QString &directory, const QString &library, const Tags &known);

    QList<Album> m_albums;
    // By first file and its date, so that each album is only read once.
    Tags m_tags;
    QFutureWatcher<Result> m_scan;
};
