#include "settings.h"

#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
#include <QQmlEngine>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
struct Definition {
    QString key;
    QVariant fallback;
    // Of a number.
    int minimum = 0;
    int maximum = 0;
    // Of a text, or empty for any.
    QStringList choices = {};
    const char *variable = nullptr;
};

const QList<Definition> &definitions()
{
    static const QList<Definition> list{
        {.key = u"appearance/corners"_s, .fallback = u"auto"_s, .choices = {u"auto"_s, u"round"_s, u"square"_s}},
        {.key = u"appearance/iconTheme"_s, .fallback = QString(), .variable = "HYPOCRISY_ICON_THEME"},
        {.key = u"bar/weather"_s, .fallback = true},
        {.key = u"bar/cpu"_s, .fallback = true},
        {.key = u"bar/memory"_s, .fallback = true},
        {.key = u"bar/volume"_s, .fallback = true},
        {.key = u"bar/network"_s, .fallback = true},
        {.key = u"bar/battery"_s, .fallback = true},
        {.key = u"bar/clock"_s, .fallback = u"auto"_s, .choices = {u"auto"_s, u"24"_s, u"12"_s}},
        {.key = u"calendar/firstDay"_s, .fallback = u"auto"_s, .choices = {u"auto"_s, u"monday"_s, u"sunday"_s}},
        {.key = u"notifications/enabled"_s, .fallback = true, .variable = "HYPOCRISY_NOTIFICATIONS"},
        {.key = u"notifications/seconds"_s, .fallback = 5, .minimum = 2, .maximum = 30},
        {.key = u"notifications/banners"_s, .fallback = 4, .minimum = 1, .maximum = 8},
        {.key = u"notifications/corner"_s, .fallback = u"top-right"_s,
         .choices = {u"top-left"_s, u"top-right"_s, u"bottom-left"_s, u"bottom-right"_s}},
        {.key = u"battery/low"_s, .fallback = 10, .minimum = 5, .maximum = 50},
        {.key = u"battery/critical"_s, .fallback = 3, .minimum = 1, .maximum = 20},
        {.key = u"weather/location"_s, .fallback = QString(), .variable = "HYPOCRISY_WEATHER_LOCATION"},
        {.key = u"programs/terminal"_s, .fallback = QString(), .variable = "TERMINAL"},
        {.key = u"folders/music"_s, .fallback = QString(), .variable = "HYPOCRISY_MUSIC_DIR"},
        {.key = u"folders/wallpapers"_s, .fallback = QString(), .variable = "HYPOCRISY_WALLPAPER_DIR"},
    };
    return list;
}

const Definition *find(const QString &key)
{
    const auto found = std::find_if(definitions().cbegin(), definitions().cend(),
                                    [&](const Definition &definition) { return definition.key == key; });
    return found == definitions().cend() ? nullptr : &*found;
}

// The value with the right type, or an invalid one. The file only has text.
QVariant validate(const Definition &definition, const QVariant &value)
{
    // Text with a comma, written by hand without quotes.
    const QString text = (value.typeId() == QMetaType::QStringList ? value.toStringList().join(u", "_s)
                                                                   : value.toString()).trimmed();
    switch (definition.fallback.typeId()) {
    case QMetaType::Bool:
        if (text == "true"_L1 || text == "1"_L1)
            return true;
        if (text == "false"_L1 || text == "0"_L1)
            return false;
        return {};
    case QMetaType::Int: {
        bool ok = false;
        const int number = qRound(text.toDouble(&ok));
        return ok && number >= definition.minimum && number <= definition.maximum ? QVariant(number) : QVariant();
    }
    default:
        return definition.choices.isEmpty() || definition.choices.contains(text) ? QVariant(text) : QVariant();
    }
}
}

Settings *Settings::s_instance = nullptr;

Settings::Settings(const QString &path, QObject *parent) : QObject(parent), m_path(path)
{
    s_instance = this;
    for (const Definition &definition : definitions()) {
        if (!definition.variable || qEnvironmentVariableIsEmpty(definition.variable))
            continue;
        const QVariant value = validate(definition, qEnvironmentVariable(definition.variable));
        if (!value.isValid())
            continue;
        m_locked.insert(definition.key, QString::fromLatin1(definition.variable));
        m_forced.insert(definition.key, value);
    }

    // Editors replace the file, so follow its directory too.
    const QString directory = QFileInfo(m_path).absolutePath();
    QDir().mkpath(directory);
    m_watcher.addPath(directory);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Settings::load);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Settings::load);

    // A slider sends many values; write once it settles.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(300ms);
    connect(&m_saveTimer, &QTimer::timeout, this, &Settings::save);
    update();
    load();
}

Settings::~Settings()
{
    if (m_saveTimer.isActive())
        save();
    s_instance = nullptr;
}

Settings *Settings::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString Settings::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/hypocrisy/hypocrisy.conf"_L1;
}

void Settings::load()
{
    if (QFile::exists(m_path) && !m_watcher.files().contains(m_path))
        m_watcher.addPath(m_path);
    // A change of ours is about to replace it.
    if (m_saveTimer.isActive())
        return;

    QVariantMap stored;
    const QSettings file(m_path, QSettings::IniFormat);
    for (const Definition &definition : definitions()) {
        if (!file.contains(definition.key))
            continue;
        const QVariant value = validate(definition, file.value(definition.key));
        if (!value.isValid())
            qWarning("%s: %s is not valid", qPrintable(m_path), qPrintable(definition.key));
        else if (value != definition.fallback)
            stored.insert(definition.key, value);
    }
    if (stored == m_stored)
        return;
    m_stored = stored;
    update();
}

void Settings::update()
{
    m_values.clear();
    for (const Definition &definition : definitions())
        m_values.insert(definition.key, definition.fallback);
    m_values.insert(m_stored);
    m_values.insert(m_forced);
    emit aboutToNotify();
    emit changed();
}

void Settings::save()
{
    QSettings file(m_path, QSettings::IniFormat);
    for (const Definition &definition : definitions()) {
        if (m_stored.contains(definition.key))
            file.setValue(definition.key, m_stored.value(definition.key));
        else
            file.remove(definition.key);
    }
    file.sync();
    const QString error = file.status() == QSettings::NoError ? QString() : u"Cannot save %1"_s.arg(m_path);
    if (!error.isEmpty())
        qWarning("%s", qPrintable(error));
    if (error != m_error) {
        m_error = error;
        emit errorChanged();
    }
}

void Settings::set(const QString &key, const QVariant &value)
{
    const Definition *definition = find(key);
    if (!definition || m_locked.contains(key))
        return;
    const QVariant valid = validate(*definition, value);
    if (!valid.isValid() || valid == m_values.value(key))
        return;
    if (valid == definition->fallback)
        m_stored.remove(key);
    else
        m_stored.insert(key, valid);
    m_saveTimer.start();
    update();
}

void Settings::reset(const QString &key)
{
    if (const Definition *definition = find(key))
        set(key, definition->fallback);
}

QString Settings::folder(const QString &key) const
{
    const QString path = value(key).toString();
    if (path == "~"_L1 || path.startsWith("~/"_L1))
        return QDir::homePath() + path.sliced(1);
    return path;
}

QString Settings::problem(const QString &type, const QString &text) const
{
    if (text.isEmpty())
        return {};
    if (type == "folder"_L1) {
        const QString path = text.startsWith("~/"_L1) ? QDir::homePath() + text.sliced(1) : text;
        return QFileInfo(path).isDir() ? QString() : u"No such folder"_s;
    }
    if (type == "program"_L1 && QStandardPaths::findExecutable(text).isEmpty())
        return u"Not installed"_s;
    return {};
}

QString Settings::time(const QDateTime &time) const
{
    const QString format = value(u"bar/clock"_s).toString();
    const QLocale locale;
    if (format == "24"_L1)
        return locale.toString(time.time(), u"HH:mm"_s);
    if (format == "12"_L1)
        // Some languages have long words for AM and PM.
        return QLocale::c().toString(time.time(), u"h:mm AP"_s);
    return locale.toString(time.time(), QLocale::ShortFormat);
}

QStringList Settings::iconThemes() const
{
    QStringList themes;
    for (const QString &path : QIcon::themeSearchPaths()) {
        const QDir directory(path);
        for (const QString &name : directory.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString index = directory.filePath(name + "/index.theme"_L1);
            // Cursor themes have no directories of icons.
            if (name != "hicolor"_L1 && !themes.contains(name) && QFile::exists(index)
                && QSettings(index, QSettings::IniFormat).contains("Icon Theme/Directories"))
                themes << name;
        }
    }
    themes.sort(Qt::CaseInsensitive);
    return themes;
}
