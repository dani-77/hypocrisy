#pragma once

#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>

#ifdef __linux__
#include <csignal>
#include <sys/prctl.h>
#endif

// Shared by the classes that run pactl.
namespace Pulse {
// Without a server, pactl starts a PulseAudio of its own (libpulse's
// autospawn). When the shell comes up before pipewire-pulse, that one takes the
// sound card and leaves PipeWire without it.
inline bool serverListening()
{
    if (qEnvironmentVariableIsSet("PULSE_SERVER"))
        return true;
    QString directory = qEnvironmentVariable("PULSE_RUNTIME_PATH");
    if (directory.isEmpty())
        directory = qEnvironmentVariable("XDG_RUNTIME_DIR") + QStringLiteral("/pulse");
    return QFileInfo::exists(directory + QStringLiteral("/native"));
}

// For a process whose output is read: pactl translates it.
inline void prepare(QProcess &process)
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(environment);
    process.setStandardErrorFile(QProcess::nullDevice());
}

// For `pactl subscribe`, which should not stay behind if the shell is killed.
inline void prepareEvents(QProcess &process)
{
    prepare(process);
#ifdef __linux__
    process.setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });
#endif
}
}
