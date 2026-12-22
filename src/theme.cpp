#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
QString mixPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/d77/theme-mix"_L1;
}
}

QString Theme::palettePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/d77/palette.json"_L1;
}

Theme::Theme(QObject *parent) : QObject(parent)
{
    // Files are replaced, not rewritten, so follow their directories too.
    for (const QString &path : {palettePath(), mixPath()}) {
        const QString directory = QFileInfo(path).absolutePath();
        QDir().mkpath(directory);
        m_watcher.addPath(directory);
    }
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Theme::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Theme::reload);

    // A slider sends many values; write once it settles.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(160ms);
    connect(&m_saveTimer, &QTimer::timeout, this, &Theme::save);
    reload();
}

void Theme::reload()
{
    for (const QString &path : {palettePath(), mixPath()}) {
        if (QFile::exists(path) && !m_watcher.files().contains(path))
            m_watcher.addPath(path);
    }

    QVariantMap palette;
    QFile paletteFile(palettePath());
    if (paletteFile.open(QIODevice::ReadOnly))
        palette = QJsonDocument::fromJson(paletteFile.readAll()).object().toVariantMap();
    if (palette != m_palette) {
        m_palette = palette;
        emit paletteChanged();
    }

    if (m_saveTimer.isActive())
        return;
    qreal mix = 0;
    QFile mixFile(mixPath());
    if (mixFile.open(QIODevice::ReadOnly))
        mix = std::clamp(mixFile.readAll().trimmed().toDouble(), 0.0, 1.0);
    if (!qFuzzyCompare(1 + mix, 1 + m_mix)) {
        m_mix = mix;
        emit mixChanged();
    }
}

void Theme::setMix(qreal mix)
{
    mix = std::clamp(mix, 0.0, 1.0);
    if (qFuzzyCompare(1 + mix, 1 + m_mix))
        return;
    m_mix = mix;
    m_saveTimer.start();
    emit mixChanged();
}

void Theme::save()
{
    QSaveFile file(mixPath());
    if (!file.open(QIODevice::WriteOnly) || file.write(QByteArray::number(m_mix, 'f', 2) + '\n') < 0
        || !file.commit())
        qWarning("Cannot save %s: %s", qPrintable(mixPath()), qPrintable(file.errorString()));
}
