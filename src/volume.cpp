#include "volume.h"

#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>

#include <algorithm>
#include <csignal>
#include <sys/prctl.h>

using namespace std::chrono_literals;

namespace {
constexpr int MaxVolume = 100;
const QString Sink = QStringLiteral("@DEFAULT_SINK@");

// Without a server, pactl starts a PulseAudio of its own (libpulse's
// autospawn). When the shell comes up before pipewire-pulse, that one takes the
// sound card and leaves PipeWire without it.
bool serverListening()
{
    if (qEnvironmentVariableIsSet("PULSE_SERVER"))
        return true;
    QString directory = qEnvironmentVariable("PULSE_RUNTIME_PATH");
    if (directory.isEmpty())
        directory = qEnvironmentVariable("XDG_RUNTIME_DIR") + QStringLiteral("/pulse");
    return QFileInfo::exists(directory + QStringLiteral("/native"));
}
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
        const QByteArray data = m_reader.readAllStandardOutput();
        // Older than the change being made.
        if (m_writer.state() != QProcess::NotRunning) {
            m_refresh.start();
            return;
        }
        static const QRegularExpression levelPattern(QStringLiteral("(\\d+)%"));
        const QString output = QString::fromUtf8(data);
        const QRegularExpressionMatch match = levelPattern.match(output);
        if (code == 0 && match.hasMatch())
            update(match.captured(1).toInt(), output.contains(QLatin1String("Mute: yes")));
        else
            update(-1, false);
    });

    m_writer.setStandardOutputFile(QProcess::nullDevice());
    connect(&m_writer, &QProcess::finished, this, [this] {
        m_refresh.start();
        QMetaObject::invokeMethod(this, &Volume::write, Qt::QueuedConnection);
    });

    subscribe();
}

Volume::~Volume()
{
    for (QProcess *process : {&m_events, &m_reader, &m_writer}) {
        process->disconnect(this);
        process->terminate();
        process->waitForFinished(500);
    }
}

void Volume::subscribe()
{
    m_retry.setInterval(2s);
    if (!serverListening()) {
        m_retry.start();
        return;
    }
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
    m_pendingLevel = target;
    // Show it at once, so quick steps add up; the sink event confirms it.
    update(target, m_muted);
    write();
}

void Volume::toggleMute()
{
    if (m_level < 0)
        return;
    m_pendingMute = true;
    update(m_level, !m_muted);
    write();
}

// One change at a time: two pactl running together could finish in any order.
void Volume::write()
{
    if (m_writer.state() != QProcess::NotRunning)
        return;
    if (m_pendingMute) {
        m_pendingMute = false;
        m_writer.start(QStringLiteral("pactl"), {QStringLiteral("set-sink-mute"), Sink,
                                                 m_muted ? QStringLiteral("1") : QStringLiteral("0")});
    } else if (m_pendingLevel >= 0) {
        const QString level = QString::number(m_pendingLevel) + QLatin1Char('%');
        m_pendingLevel = -1;
        m_writer.start(QStringLiteral("pactl"), {QStringLiteral("set-sink-volume"), Sink, level});
    }
}
