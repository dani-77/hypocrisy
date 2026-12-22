#include "volume.h"

#include <QProcessEnvironment>
#include <QRegularExpression>

#include <algorithm>
#include <csignal>
#include <sys/prctl.h>

using namespace std::chrono_literals;

namespace {
constexpr int MaxVolume = 100;
const QString Sink = QStringLiteral("@DEFAULT_SINK@");
}

Volume::Volume(QObject *parent) : QObject(parent)
{
    // pactl translates its output.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    m_events.setProcessEnvironment(environment);
    m_reader.setProcessEnvironment(environment);
    m_events.setStandardErrorFile(QProcess::nullDevice());
    m_reader.setStandardErrorFile(QProcess::nullDevice());
    // Do not leave the subscription behind if the shell is killed.
    m_events.setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });

    // One change makes several events; read once after the last.
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(80ms);
    connect(&m_refresh, &QTimer::timeout, this, &Volume::read);

    m_retry.setSingleShot(true);
    m_retry.setInterval(2s);
    connect(&m_retry, &QTimer::timeout, this, &Volume::subscribe);

    connect(&m_events, &QProcess::started, &m_refresh, qOverload<>(&QTimer::start));
    connect(&m_events, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_events.canReadLine()) {
            const QByteArray line = m_events.readLine();
            if (line.contains(" on sink ") || line.contains(" on server "))
                m_refresh.start();
        }
    });
    // The sound server went away or is not there yet.
    connect(&m_events, &QProcess::finished, this, [this] {
        update(-1, false);
        m_retry.start();
    });
    connect(&m_events, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            m_retry.start(30s);
    });

    connect(&m_reader, &QProcess::finished, this, [this](int code) {
        static const QRegularExpression levelPattern(QStringLiteral("(\\d+)%"));
        const QString output = QString::fromUtf8(m_reader.readAllStandardOutput());
        const QRegularExpressionMatch match = levelPattern.match(output);
        if (code == 0 && match.hasMatch())
            update(match.captured(1).toInt(), output.contains(QLatin1String("Mute: yes")));
        else
            update(-1, false);
    });

    subscribe();
}

Volume::~Volume()
{
    for (QProcess *process : {&m_events, &m_reader}) {
        process->disconnect(this);
        process->terminate();
        process->waitForFinished(500);
    }
}

void Volume::subscribe()
{
    m_retry.setInterval(2s);
    m_events.start(QStringLiteral("pactl"), {QStringLiteral("subscribe")});
}

void Volume::read()
{
    if (m_reader.state() != QProcess::NotRunning) {
        m_refresh.start();
        return;
    }
    m_reader.start(QStringLiteral("sh"),
                   {QStringLiteral("-c"),
                    QStringLiteral("pactl get-sink-volume \"$1\" && pactl get-sink-mute \"$1\""),
                    QStringLiteral("sh"), Sink});
}

void Volume::update(int level, bool muted)
{
    if (level == m_level && muted == m_muted)
        return;
    m_level = level;
    m_muted = muted;
    emit changed();
}

void Volume::adjust(int percent)
{
    if (m_level < 0 || percent == 0)
        return;
    // Never raise above 100%, but let a louder sink come down in steps.
    const int target = std::clamp(m_level + percent, 0, std::max(MaxVolume, m_level));
    if (target == m_level)
        return;
    QProcess::startDetached(QStringLiteral("pactl"),
                            {QStringLiteral("set-sink-volume"), Sink,
                             QString::number(target) + QLatin1Char('%')});
    // Show it at once, so quick steps add up; the sink event confirms it.
    update(target, m_muted);
}

void Volume::toggleMute()
{
    QProcess::startDetached(QStringLiteral("pactl"),
                            {QStringLiteral("set-sink-mute"), Sink, QStringLiteral("toggle")});
}
