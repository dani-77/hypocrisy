#pragma once

#include "dbusproperties.h"

#include <QObject>
#include <QQuickImageProvider>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

// One StatusNotifier icon.
class TrayItem : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Made by SystemTray")
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QUrl icon READ icon NOTIFY changed)
    // A click should open the menu.
    Q_PROPERTY(bool onlyMenu READ onlyMenu NOTIFY changed)
    Q_PROPERTY(QString service READ service CONSTANT)
    // Empty without a menu.
    Q_PROPERTY(QString menuPath READ menuPath NOTIFY changed)

public:
    TrayItem(const QString &service, const QString &path, QObject *parent);
    ~TrayItem() override;

    QString service() const { return m_service; }
    QString path() const { return m_path; }
    bool ready() const { return m_ready; }
    QString title() const;
    QUrl icon() const;
    bool onlyMenu() const { return m_properties.value(QStringLiteral("ItemIsMenu")).toBool(); }
    QString menuPath() const;

    // x and y are where the icon is on the screen.
    Q_INVOKABLE void activate(int x, int y);
    Q_INVOKABLE void secondaryActivate(int x, int y);
    // For programs that draw their own menu.
    Q_INVOKABLE void contextMenu(int x, int y);
    Q_INVOKABLE void scroll(int delta, bool horizontal);

signals:
    void changed();
    void readyChanged();
    // The program does not handle clicks.
    void menuWanted();

private:
    void update();
    QDBusMessage call(const QString &method, const QVariantList &arguments) const;

    QString m_service;
    QString m_path;
    DBusProperties m_properties;
    QTimer m_refreshTimer;
    int m_id;
    int m_revision = 0;
    bool m_ready = false;
};

// Tray icons for QML, as image://tray/ID/REVISION.
class TrayIconProvider : public QQuickImageProvider
{
public:
    TrayIconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};
