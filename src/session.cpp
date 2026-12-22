#include "session.h"

#include "layershell.h"

#include <QFile>
#include <QTemporaryFile>

using namespace Qt::StringLiterals;

void Session::run(const QString &action)
{
    if (m_process)
        return;

    // No parent on purpose: a QProcess kills its program when destroyed, and
    // closing the shell must not take the screen locker with it. For the same
    // reason errors go to a file, not to a pipe that closes with the shell.
    auto *process = new QProcess;
    auto *errors = new QTemporaryFile(process);
    if (errors->open())
        process->setStandardErrorFile(errors->fileName());
    process->setStandardOutputFile(QProcess::nullDevice());
    m_process = process;

    const auto finish = [this, process, errors, action](bool ok) {
        const QString message = QString::fromUtf8(errors->readAll()).trimmed();
        process->deleteLater();
        m_process.clear();
        if (!ok)
            emit failed(action, message);
    };
    connect(process, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus status) {
        finish(code == 0 && status == QProcess::NormalExit);
    });
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(false);
    });

    if (action == "lock"_L1) {
        process->start(u"amorphis"_s, {u"--backend"_s, LayerShell::active() ? u"wayland"_s : u"x11"_s});
        return;
    }
    QFile script(u":/hypocrisy/scripts/session.sh"_s);
    if (!script.open(QIODevice::ReadOnly))
        qFatal("The session script is missing from the executable");
    process->start(u"sh"_s, {u"-c"_s, QString::fromUtf8(script.readAll()), u"session"_s, action});
}
