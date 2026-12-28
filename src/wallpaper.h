#pragma once

#include "rootpixmap.h"

#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <memory>

// Draws the wallpaper, or a backdrop without one, and has Matugen make its
// palette. On X11 it goes on the root window; on Wayland, Background.qml shows it.
class Wallpaper : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString directory READ directory NOTIFY directoryChanged)
    Q_PROPERTY(QStringList nameFilters READ nameFilters CONSTANT)
    // Empty for the backdrop.
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentPathChanged)
    // Whether currentPath is known yet.
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)

public:
    explicit Wallpaper(QObject *parent = nullptr);
    ~Wallpaper() override;

    QString directory() const;
    QStringList nameFilters() const;
    QString currentPath() const { return m_currentPath; }
    bool ready() const { return m_ready; }
    bool busy() const { return m_drawing || m_matugen.state() != QProcess::NotRunning; }
    QString message() const { return m_message; }

    Q_INVOKABLE void apply(const QString &path);
    Q_INVOKABLE void clear() { apply(QString()); }
    Q_INVOKABLE void restore();

signals:
    void directoryChanged();
    void currentPathChanged();
    void readyChanged();
    void busyChanged();
    void messageChanged();

private:
    void draw(const QString &path);
    void drawn(const QString &path, const QString &error);
    void setReady();
    void generatePalette();
    void finishPalette(bool ok);
    void setMessage(const QString &message);

    QString m_currentPath;
    QString m_message;
    RootPixmap::Layout m_layout;
    QTimer m_layoutTimer;
    bool m_ready = false;
    bool m_drawing = false;
    // Only the latest request matters while one is being drawn.
    bool m_pending = false;
    QString m_pendingPath;

    QProcess m_matugen;
    std::unique_ptr<QTemporaryDir> m_matugenDir;
    QString m_paletteSource;
};
