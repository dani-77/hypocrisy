#pragma once

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// What the user can change, from ~/.config/hypocrisy/hypocrisy.conf. The file only
// has what is not the default, and can be edited while the shell runs. An
// environment variable, for the settings that have one, wins over the file.
class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // By key, such as "bar/weather". All of them, always valid.
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    // Keys that are not at their default.
    Q_PROPERTY(QStringList modified READ modified NOTIFY changed)
    // Keys set by the environment, with the name of the variable.
    Q_PROPERTY(QVariantMap locked READ locked CONSTANT)
    Q_PROPERTY(QStringList iconThemes READ iconThemes CONSTANT)
    // Why the last change could not be saved, or empty.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    // main() makes the only one.
    static Settings *create(QQmlEngine *, QJSEngine *);
    static Settings *instance() { return s_instance; }

    // Another path is for the tests. No default argument: QML would build its own
    // instead of calling create().
    Settings(const QString &path, QObject *parent);
    ~Settings() override;
    static QString defaultPath();

    QVariantMap values() const { return m_values; }
    QVariant value(const QString &key) const { return m_values.value(key); }
    // A directory, with ~ replaced.
    QString folder(const QString &key) const;
    QStringList modified() const { return m_stored.keys(); }
    QVariantMap locked() const { return m_locked; }
    QStringList iconThemes() const;
    QString error() const { return m_error; }

    // Ignores values that are not valid.
    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    Q_INVOKABLE void reset(const QString &key);
    // What is wrong with a folder or a program, or empty.
    Q_INVOKABLE QString problem(const QString &type, const QString &text) const;
    // A time as the clock shows it.
    Q_INVOKABLE QString time(const QDateTime &time) const;

signals:
    // Before changed(), for what has to be ready when QML reacts to that. QML
    // comes before the slots in C++.
    void aboutToNotify();
    void changed();
    void errorChanged();

private:
    void load();
    void save();
    void update();

    static Settings *s_instance;
    QString m_path;
    QVariantMap m_values;
    // Valid ones from the file that are not the default.
    QVariantMap m_stored;
    QVariantMap m_locked;
    QVariantMap m_forced;
    QString m_error;
    QFileSystemWatcher m_watcher;
    QTimer m_saveTimer;
};
