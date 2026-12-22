#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include <cstdio>

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "xcb");

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("hypocrisy"));
    app.setApplicationVersion(QStringLiteral(HYPOCRISY_VERSION));
    // Unplugging a monitor closes its bar.
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Desktop shell for Xorg and wmd77"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    if (app.platformName() != QLatin1String("xcb")) {
        std::fputs("hypocrisy: an X11 session is required\n", stderr);
        return 1;
    }

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Hypocrisy", "Shell");
    return app.exec();
}
