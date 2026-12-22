#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// Wallpaper palette and how much of it to mix in. Both files are shared with
// ATG and the other d77 shells.
class Theme : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Matugen colors by name, plus "source", the wallpaper they come from.
    Q_PROPERTY(QVariantMap palette READ palette NOTIFY paletteChanged)
    Q_PROPERTY(qreal mix READ mix WRITE setMix NOTIFY mixChanged)

public:
    explicit Theme(QObject *parent = nullptr);

    static QString palettePath();

    QVariantMap palette() const { return m_palette; }
    qreal mix() const { return m_mix; }
    void setMix(qreal mix);

signals:
    void paletteChanged();
    void mixChanged();

private:
    void reload();
    void save();

    QFileSystemWatcher m_watcher;
    QTimer m_saveTimer;
    QVariantMap m_palette;
    qreal m_mix = 0;
};
