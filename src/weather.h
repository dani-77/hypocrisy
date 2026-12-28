#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Current weather from wttr.in, for the place in the settings or wherever
// the connection seems to be.
class Weather : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // "⛅ +14°C", empty until known.
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(QString place READ place NOTIFY changed)
    Q_PROPERTY(bool failed READ failed NOTIFY changed)

public:
    explicit Weather(QObject *parent = nullptr);

    QString summary() const { return m_summary; }
    QString place() const { return m_place; }
    // The last request failed; an older summary may remain.
    bool failed() const { return m_failed; }

signals:
    void changed();

private:
    void request();

    QNetworkAccessManager m_network;
    QTimer m_timer;
    QString m_location;
    QString m_summary;
    QString m_place;
    bool m_failed = false;
};
