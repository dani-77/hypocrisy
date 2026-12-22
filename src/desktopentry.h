#pragma once

#include <QString>
#include <QStringList>

#include <optional>

// An application's .desktop file.
struct DesktopEntry {
    QString id;
    QString name;
    QString genericName;
    QString comment;
    QStringList keywords;
    QString icon;
    QStringList command;
    QString workingDirectory;
    bool terminal = false;
    // Not for the menu: NoDisplay, Hidden, OnlyShowIn, TryExec...
    bool hidden = false;

    // Languages in order of preference ("pt_PT", "pt"), and the names in
    // XDG_CURRENT_DESKTOP. Nothing if the file is not an application.
    static std::optional<DesktopEntry> parse(const QString &data, const QString &path,
                                             const QStringList &languages, const QStringList &desktops);

    // "pt_PT.UTF-8@euro" gives pt_PT@euro, pt_PT, pt@euro, pt.
    static QStringList languages(const QString &locale);
};
