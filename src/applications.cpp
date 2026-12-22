#include "applications.h"

#include <QDir>
#include <QDirIterator>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
// Lower case and without accents, so "aplicacoes" finds "Aplicações".
QString fold(const QString &text)
{
    QString result;
    for (const QChar c : text.normalized(QString::NormalizationForm_D)) {
        if (c.category() != QChar::Mark_NonSpacing)
            result += c;
    }
    return result.toLower();
}

// 0 is the best match, -1 is none.
int rank(const DesktopEntry &entry, const QString &query)
{
    const QString name = fold(entry.name);
    if (name.startsWith(query))
        return 0;
    if (name.contains(u' ' + query))
        return 1;
    if (name.contains(query))
        return 2;
    if (fold(entry.genericName).contains(query))
        return 3;
    for (const QString &keyword : entry.keywords) {
        if (fold(keyword).contains(query))
            return 3;
    }
    return -1;
}

QStringList userLanguages()
{
    for (const char *name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        const QString locale = qEnvironmentVariable(name);
        if (!locale.isEmpty())
            return DesktopEntry::languages(locale);
    }
    return {};
}
}

Applications::Applications(QObject *parent) : QObject(parent)
{
    // Installing a package touches these directories many times.
    m_reload.setSingleShot(true);
    m_reload.setInterval(500ms);
    connect(&m_reload, &QTimer::timeout, this, [this] {
        load();
        emit changed();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload, qOverload<>(&QTimer::start));
    load();
}

void Applications::load()
{
    m_entries.clear();
    QSet<QString> seen;
    const QStringList languages = userLanguages();
    const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(u':', Qt::SkipEmptyParts);

    // The user's directory comes first and hides system entries with the same id.
    for (const QString &root : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        const QDir directory(root);
        if (!directory.exists())
            continue;
        if (!m_watcher.directories().contains(root))
            m_watcher.addPath(root);
        QDirIterator files(root, {u"*.desktop"_s}, QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const QString path = files.next();
            const QString id = directory.relativeFilePath(path).replace(u'/', u'-');
            QFile file(path);
            if (seen.contains(id) || !file.open(QIODevice::ReadOnly))
                continue;
            seen.insert(id);
            auto entry = DesktopEntry::parse(QString::fromUtf8(file.readAll()), path, languages, desktops);
            if (entry && !entry->hidden) {
                entry->id = id;
                m_entries << *entry;
            }
        }
    }

    // By hand, because Qt without ICU cannot ignore case when it collates.
    std::sort(m_entries.begin(), m_entries.end(), [](const DesktopEntry &a, const DesktopEntry &b) {
        const int order = fold(a.name).compare(fold(b.name));
        return order ? order < 0 : a.id < b.id;
    });
}

QVariantList Applications::search(const QString &text) const
{
    const QString query = fold(text.trimmed());
    QList<std::pair<int, const DesktopEntry *>> matches;
    for (const DesktopEntry &entry : m_entries) {
        if (const int score = rank(entry, query); score >= 0)
            matches.emplaceBack(score, &entry);
    }
    // Entries with the same rank stay in alphabetical order.
    std::stable_sort(matches.begin(), matches.end(), [](const auto &a, const auto &b) { return a.first < b.first; });

    QVariantList result;
    for (const auto &[score, entry] : matches) {
        result << QVariantMap{{u"id"_s, entry->id}, {u"name"_s, entry->name},
                              {u"comment"_s, entry->comment}, {u"icon"_s, entry->icon}};
    }
    return result;
}

void Applications::launch(const QString &id)
{
    const auto entry = std::find_if(m_entries.cbegin(), m_entries.cend(),
                                    [&](const DesktopEntry &candidate) { return candidate.id == id; });
    if (entry == m_entries.cend())
        return;
    if (entry->terminal)
        runInTerminal(entry->command, entry->workingDirectory);
    else
        start(entry->command, entry->workingDirectory);
}

QStringList Applications::terminal()
{
    const QStringList candidates{qEnvironmentVariable("TERMINAL"), u"st"_s, u"alacritty"_s, u"kitty"_s,
                                 u"xfce4-terminal"_s, u"terminator"_s, u"wezterm"_s, u"xterm"_s};
    for (const QString &candidate : candidates) {
        const QString path = candidate.isEmpty() ? QString() : QStandardPaths::findExecutable(candidate);
        if (path.isEmpty())
            continue;
        const QString name = QFileInfo(path).fileName();
        if (name == "xfce4-terminal"_L1 || name == "terminator"_L1)
            return {path, u"-x"_s};
        if (name == "wezterm"_L1)
            return {path, u"start"_s, u"--"_s};
        return {path, u"-e"_s};
    }
    return {};
}

void Applications::runInTerminal(const QStringList &command, const QString &directory)
{
    const QStringList prefix = terminal();
    if (prefix.isEmpty())
        qWarning("No terminal found. Set TERMINAL or install a supported one.");
    else
        start(prefix + command, directory);
}

void Applications::start(const QStringList &command, const QString &directory)
{
    QProcess process;
    process.setProgram(command.first());
    process.setArguments(command.sliced(1));
    process.setWorkingDirectory(directory.isEmpty() ? QDir::homePath() : directory);
    process.setStandardInputFile(QProcess::nullDevice());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    if (!process.startDetached())
        qWarning("Cannot start %s: %s", qPrintable(command.first()), qPrintable(process.errorString()));
}
