#include "albums.h"

#include "settings.h"

#include "textfold.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QtConcurrentRun>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
bool isMusic(const QString &path)
{
    static const QSet<QString> suffixes{u"mp3"_s, u"flac"_s, u"ogg"_s, u"opus"_s, u"m4a"_s, u"wav"_s, u"wma"_s};
    return suffixes.contains(path.section(u'.', -1).toLower());
}

Albums::Album readTags(const QString &file)
{
    QProcess ffprobe;
    ffprobe.setStandardErrorFile(QProcess::nullDevice());
    ffprobe.start(u"ffprobe"_s, {u"-v"_s, u"error"_s, u"-of"_s, u"json"_s, u"-show_entries"_s,
                                 u"format_tags:stream_tags"_s, file});
    if (!ffprobe.waitForFinished(5000))
        return {};
    // Upper case in FLAC, lower case in MP3; Ogg has them in the stream.
    QHash<QString, QString> tags;
    const QJsonObject root = QJsonDocument::fromJson(ffprobe.readAllStandardOutput()).object();
    const auto collect = [&tags](const QJsonObject &from) {
        const QJsonObject values = from["tags"_L1].toObject();
        for (auto it = values.begin(); it != values.end(); ++it) {
            if (!tags.contains(it.key().toLower()))
                tags.insert(it.key().toLower(), it->toString().simplified());
        }
    };
    collect(root["format"_L1].toObject());
    for (const QJsonValue &stream : root["streams"_L1].toArray())
        collect(stream.toObject());
    const QString artist = tags.value(u"album_artist"_s, tags.value(u"albumartist"_s));
    return {{}, artist.isEmpty() ? tags.value(u"artist"_s) : artist, tags.value(u"album"_s)};
}
}

Albums::Albums(QObject *parent) : QObject(parent)
{
    connect(Settings::instance(), &Settings::changed, this, &Albums::directoryChanged);
    connect(&m_scan, &QFutureWatcher<Result>::finished, this, [this] {
        const Result result = m_scan.result();
        m_albums = result.albums;
        m_tags = result.tags;
        emit changed();
    });
}

QString Albums::directory() const
{
    const QString folder = Settings::instance()->folder(u"folders/music"_s);
    return folder.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::MusicLocation) : folder;
}

void Albums::reload()
{
    if (m_scan.isRunning())
        return;
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    m_scan.setFuture(QtConcurrent::run(scan, directory(), config + "/cmus/lib.pl"_L1, m_tags));
    emit changed();
}

Albums::Result Albums::scan(const QString &directory, const QString &library, const Tags &known)
{
    // Directory to its first file.
    QMap<QString, QString> albums;
    const auto add = [&albums](const QString &file) {
        QString &first = albums[file.section(u'/', 0, -2)];
        if (first.isEmpty() || file < first)
            first = file;
    };
    QDirIterator files(directory, QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
    while (files.hasNext()) {
        const QString file = files.next();
        if (isMusic(file))
            add(file);
    }
    QFile list(library);
    if (list.open(QIODevice::ReadOnly)) {
        for (const QByteArray &line : list.readAll().split('\n')) {
            const QString file = QString::fromUtf8(line);
            // It can also hold streams, and files that are gone.
            if (file.startsWith(u'/') && isMusic(file) && QFile::exists(file))
                add(file);
        }
    }

    const bool haveTags = !QStandardPaths::findExecutable(u"ffprobe"_s).isEmpty();
    Result result;
    for (auto it = albums.cbegin(); it != albums.cend(); ++it) {
        const QString key = it.value() + u'\n' + QFileInfo(it.value()).lastModified().toString(Qt::ISODateWithMs);
        Album album = known.value(key);
        if (haveTags && !known.contains(key))
            album = readTags(it.value());
        result.tags.insert(key, album);

        // Without tags, the usual Artist/Album layout says it.
        album.path = it.key();
        if (album.artist.isEmpty())
            album.artist = album.path.section(u'/', -2, -2);
        if (album.name.isEmpty())
            album.name = album.path.section(u'/', -1);
        result.albums << album;
    }
    std::stable_sort(result.albums.begin(), result.albums.end(), [](const Album &a, const Album &b) {
        const int artist = fold(a.artist).compare(fold(b.artist));
        return artist ? artist < 0 : fold(a.name) < fold(b.name);
    });
    return result;
}

QVariantList Albums::search(const QString &text) const
{
    const QString query = fold(text.trimmed());
    QVariantList result;
    for (const Album &album : m_albums) {
        if (fold(album.artist + u' ' + album.name).contains(query)) {
            result << QVariantMap{{u"path"_s, album.path}, {u"artist"_s, album.artist}, {u"name"_s, album.name}};
        }
    }
    return result;
}
