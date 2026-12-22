#include "desktopentry.h"

#include <QFileInfo>
#include <QHash>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace {
QString unescape(const QString &value)
{
    QString result;
    for (qsizetype i = 0; i < value.size(); ++i) {
        if (value[i] != u'\\' || i + 1 == value.size()) {
            result += value[i];
            continue;
        }
        const QChar next = value[++i];
        switch (next.unicode()) {
        case 's': result += u' '; break;
        case 'n': result += u'\n'; break;
        case 't': result += u'\t'; break;
        case 'r': result += u'\r'; break;
        case '\\': result += u'\\'; break;
        default: result += u'\\'; result += next; // \; in lists, or for Exec
        }
    }
    return result;
}

QStringList splitList(const QString &value)
{
    QStringList items(QString{});
    for (qsizetype i = 0; i < value.size(); ++i) {
        if (value[i] == u'\\' && i + 1 < value.size() && value[i + 1] == u';')
            items.last() += value[++i];
        else if (value[i] == u';')
            items << QString();
        else
            items.last() += value[i];
    }
    items.removeAll(QString());
    return items;
}

// Splits Exec into arguments. Quoted parts escape " ` $ and backslash.
QStringList splitCommand(const QString &exec)
{
    QStringList words;
    QString word;
    bool quoted = false;
    bool started = false;
    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec[i];
        if (c == u'"') {
            quoted = !quoted;
            started = true;
        } else if (c == u'\\' && i + 1 < exec.size()) {
            word += exec[++i];
            started = true;
        } else if (c.isSpace() && !quoted) {
            if (started)
                words << word;
            word.clear();
            started = false;
        } else {
            word += c;
            started = true;
        }
    }
    if (quoted)
        return {};
    if (started)
        words << word;
    return words;
}

QStringList expand(const QStringList &words, const DesktopEntry &entry, const QString &path)
{
    QStringList command;
    for (const QString &word : words) {
        if (word == "%i"_L1) {
            if (!entry.icon.isEmpty())
                command << u"--icon"_s << entry.icon;
            continue;
        }
        QString result;
        for (qsizetype i = 0; i < word.size(); ++i) {
            if (word[i] != u'%' || i + 1 == word.size()) {
                result += word[i];
                continue;
            }
            switch (word[++i].unicode()) {
            case '%': result += u'%'; break;
            case 'c': result += entry.name; break;
            case 'k': result += path; break;
            default: break; // files and URLs: there are none to open
            }
        }
        // Drop a lone %U, but keep arguments that are really empty.
        if (!result.isEmpty() || word.isEmpty())
            command << result;
    }
    return command;
}
}

QStringList DesktopEntry::languages(const QString &locale)
{
    QString base = locale;
    QString modifier;
    if (const qsizetype at = base.indexOf(u'@'); at >= 0) {
        modifier = base.mid(at);
        base.truncate(at);
    }
    if (const qsizetype dot = base.indexOf(u'.'); dot >= 0)
        base.truncate(dot);
    if (base.isEmpty() || base == "C"_L1 || base == "POSIX"_L1)
        return {};
    const QString language = base.section(u'_', 0, 0);
    QStringList result;
    for (const QString &name : {base + modifier, base, language + modifier, language}) {
        if (!result.contains(name))
            result << name;
    }
    return result;
}

std::optional<DesktopEntry> DesktopEntry::parse(const QString &data, const QString &path,
                                                const QStringList &languages, const QStringList &desktops)
{
    QHash<QString, QString> keys;
    bool inEntry = false;
    for (const QString &raw : data.split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        if (line.startsWith(u'[')) {
            if (inEntry)
                break;
            inEntry = line == "[Desktop Entry]"_L1;
            continue;
        }
        const qsizetype equals = line.indexOf(u'=');
        if (inEntry && equals > 0)
            keys.insert(line.left(equals).trimmed(), line.mid(equals + 1).trimmed());
    }

    const auto localized = [&](const QString &key) {
        for (const QString &language : languages) {
            const auto it = keys.constFind(key + u'[' + language + u']');
            if (it != keys.cend())
                return unescape(*it);
        }
        return unescape(keys.value(key));
    };
    const auto isTrue = [&](const QString &key) { return keys.value(key) == "true"_L1; };
    const auto listed = [&](const QString &key) {
        for (const QString &desktop : splitList(keys.value(key))) {
            if (desktops.contains(desktop, Qt::CaseInsensitive))
                return true;
        }
        return false;
    };

    if (keys.value(u"Type"_s) != "Application"_L1)
        return {};
    DesktopEntry entry;
    entry.name = localized(u"Name"_s);
    entry.genericName = localized(u"GenericName"_s);
    entry.comment = localized(u"Comment"_s);
    entry.keywords = splitList(localized(u"Keywords"_s));
    entry.icon = localized(u"Icon"_s);
    entry.workingDirectory = unescape(keys.value(u"Path"_s));
    entry.terminal = isTrue(u"Terminal"_s);
    entry.command = expand(splitCommand(unescape(keys.value(u"Exec"_s))), entry, path);

    const QString tryExec = unescape(keys.value(u"TryExec"_s));
    entry.hidden = isTrue(u"NoDisplay"_s) || isTrue(u"Hidden"_s) || entry.name.isEmpty() || entry.command.isEmpty()
        || listed(u"NotShowIn"_s) || (keys.contains(u"OnlyShowIn"_s) && !listed(u"OnlyShowIn"_s))
        || (!tryExec.isEmpty() && QStandardPaths::findExecutable(tryExec).isEmpty());
    return entry;
}
