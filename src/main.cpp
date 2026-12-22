#include "iconprovider.h"
#include "ipc.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication::setApplicationName(QStringLiteral("hypocrisy"));
    QCoreApplication::setApplicationVersion(QStringLiteral(HYPOCRISY_VERSION));

    // Commands do not need the GUI, so key bindings answer quickly.
    if (argc > 1 && argv[1][0] != '-') {
        QCoreApplication app(argc, argv);
        return Ipc::send(app.arguments().sliced(1));
    }

    const bool choosePlatform = qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM");
    if (choosePlatform)
        qputenv("QT_QPA_PLATFORM", "xcb");
    QGuiApplication app(argc, argv);
    // Not for the programs the launcher starts.
    if (choosePlatform)
        qunsetenv("QT_QPA_PLATFORM");
    // Unplugging a monitor closes its bar.
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Desktop shell for Xorg and wmd77\n\n") + Ipc::usage());
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    if (app.platformName() != QLatin1String("xcb")) {
        std::fputs("hypocrisy: an X11 session is required\n", stderr);
        return 1;
    }

    Ipc ipc(nullptr);
    if (!ipc.listen()) {
        std::fputs("hypocrisy: already running on this display\n", stderr);
        return 1;
    }

    IconProvider::chooseTheme();
    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Hypocrisy", "Shell");
    return app.exec();
}
