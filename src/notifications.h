#pragma once

#include <QDBusContext>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QQuickImageProvider>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>

// The notification server: programs send their notifications here over D-Bus.
// Only one can run. When there is another, such as dunst, this one waits for it
// to quit. The settings can turn it off.
class Notifications : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
    QML_ELEMENT
    QML_SINGLETON
    // Notifications come here, and not to another server.
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    // As { id, app, summary, body, icon, urgent, actions, time }, the newest
    // first. Actions are { key, label }.
    Q_PROPERTY(QVariantList history READ history NOTIFY changed)
    // Those on the screen.
    Q_PROPERTY(QVariantList banners READ banners NOTIFY changed)
    Q_PROPERTY(int unread READ unread NOTIFY changed)
    // Only urgent ones get on the screen. Remembered.
    Q_PROPERTY(bool doNotDisturb READ doNotDisturb WRITE setDoNotDisturb NOTIFY doNotDisturbChanged)
    // The history is open.
    Q_PROPERTY(bool reading READ reading WRITE setReading NOTIFY readingChanged)
    // Banners do not leave, because the pointer is on them.
    Q_PROPERTY(bool held READ held WRITE setHeld NOTIFY heldChanged)

public:
    // From the specification.
    enum CloseReason { Expired = 1, Dismissed, Closed, Undefined };

    explicit Notifications(QObject *parent = nullptr);

    bool active() const { return m_active; }
    QVariantList history() const;
    QVariantList banners() const;
    int unread() const;
    bool doNotDisturb() const { return m_doNotDisturb; }
    void setDoNotDisturb(bool on);
    bool reading() const { return m_reading; }
    void setReading(bool reading);
    bool held() const { return m_held; }
    void setHeld(bool held);

    Q_INVOKABLE void dismiss(uint id);
    Q_INVOKABLE void clear();
    // The program's own action for a click, if it has one.
    Q_INVOKABLE void activate(uint id);
    Q_INVOKABLE void invoke(uint id, const QString &action);

    // For the programs.
    Q_SCRIPTABLE uint Notify(const QString &app, uint replaces, const QString &icon, const QString &summary,
                             const QString &body, const QStringList &actions, const QVariantMap &hints, int timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QStringList GetCapabilities() const;
    // Name, vendor, version and version of the specification.
    Q_SCRIPTABLE QString GetServerInformation();

signals:
    void activeChanged();
    void changed();
    void doNotDisturbChanged();
    void readingChanged();
    void heldChanged();
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    Q_SCRIPTABLE void ActionInvoked(uint id, const QString &action);

private:
    struct Item {
        uint id = 0;
        QString app;
        QString summary;
        QString body;
        // For QML.
        QString icon;
        // Keys and labels, in turns.
        QStringList actions;
        QDateTime time;
        bool urgent = false;
        // Stays after an action.
        bool resident = false;
        // Not for the history.
        bool transient = false;
        bool banner = false;
        bool unread = false;
        // Milliseconds on the screen, or -1 until dismissed.
        int left = -1;
    };

    static QVariantMap describe(const Item &item);
    void setActive(bool active);
    void applySettings();
    qsizetype find(uint id) const;
    uint freeId();
    // Off the screen. Transient ones are closed.
    void hideBanners(const std::function<bool(const Item &)> &which);
    void close(uint id, CloseReason reason);
    void limit();
    void tick();
    void updateTimer();

    // The newest first.
    QList<Item> m_items;
    QTimer m_timer;
    uint m_lastId = 0;
    int m_revision = 0;
    bool m_active = false;
    bool m_enabled = false;
    bool m_doNotDisturb = false;
    bool m_reading = false;
    bool m_held = false;
};

// Pictures sent in a notification, as image://notification/ID/REVISION.
class NotificationImageProvider : public QQuickImageProvider
{
public:
    NotificationImageProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};
