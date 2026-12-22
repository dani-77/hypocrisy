#include "weather.h"

#include <QNetworkReply>
#include <QRegularExpression>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

Weather::Weather(QObject *parent) : QObject(parent)
{
    m_network.setTransferTimeout(10s);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &Weather::request);
    request();
}

void Weather::request()
{
    const QByteArray location = QUrl::toPercentEncoding(qEnvironmentVariable("HYPOCRISY_WEATHER_LOCATION"));
    QNetworkRequest request(QUrl::fromEncoded("https://wttr.in/" + location + "?m&format=%c%7C%t%7C%l"));
    // Browsers get a web page instead of text.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"curl/7.0"_s);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        static const QRegularExpression temperature(u"^[+-]?\\d+°C$"_s);
        const QStringList parts = QString::fromUtf8(reply->readAll()).trimmed().split(u'|');
        m_failed = reply->error() != QNetworkReply::NoError || parts.size() != 3
            || !temperature.match(parts[1].trimmed()).hasMatch();
        if (!m_failed) {
            m_summary = parts[0].trimmed() + u' ' + parts[1].trimmed();
            m_place = parts[2].trimmed();
        }
        emit changed();
        // The network is often not up yet at login.
        m_timer.start(m_failed ? 1min : 15min);
    });
}
