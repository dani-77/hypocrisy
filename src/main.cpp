#include "cmushost.h"
#include "iconprovider.h"
#include "ipc.h"
#include "layershell.h"
#include "notifications.h"
#include "settings.h"
#include "trayitem.h"
#include "wallpaperprovider.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

#include <cstdio>
#include <cstring>

namespace {
// Qt Quick aborts without it, such as in some virtual machines.
bool hasOpenGL()
{
    QOpenGLContext context;
    if (!context.create())
        return false;
    QOffscreenSurface surface;
    surface.setFormat(context.format());
    surface.create();
    return context.makeCurrent(&surface);
}
}

int main(int argc, char **argv)
{
    QCoreApplication::setApplicationName(QStringLiteral("hypocrisy"));
    QCoreApplication::setApplicationVersion(QStringLiteral(HYPOCRISY_VERSION));

    // Internal: how Cmus::start() runs cmus without a terminal.
    if (argc == 2 && std::strcmp(argv[1], "--host-cmus") == 0)
        return hostCmus();

    // Commands do not need the GUI, so key bindings answer quickly.
    if (argc > 1 && argv[1][0] != '-') {
        QCoreApplication app(argc, argv);
        return Ipc::send(app.arguments().sliced(1));
    }

    const bool choosePlatform = qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM");
    if (choosePlatform)
        qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") ? "xcb" : "wayland");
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

    if (app.platformName() != QLatin1String("xcb") && !LayerShell::active()) {
        std::fputs("hypocrisy: an X11 or Wayland session is required\n", stderr);
        return 1;
    }

    Ipc ipc(nullptr);
    if (!ipc.listen()) {
        std::fputs("hypocrisy: already running on this display\n", stderr);
        return 1;
    }

    // Unless the user already chose how to draw.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND") && qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND")
        && !hasOpenGL()) {
        std::fputs("hypocrisy: no OpenGL, drawing without the graphics card\n", stderr);
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    }

    Settings settings(Settings::defaultPath(), nullptr);
    IconProvider::chooseTheme();
    QObject::connect(&settings, &Settings::aboutToNotify, &IconProvider::chooseTheme);
    QIcon icon;
    for (const int size : {16, 22, 24, 32, 48, 64, 128, 256})
        icon.addFile(QStringLiteral(":/hypocrisy/assets/icons/%1.png").arg(size));
    app.setWindowIcon(icon);
    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    engine.addImageProvider(QStringLiteral("notification"), new NotificationImageProvider);
    engine.addImageProvider(QStringLiteral("tray"), new TrayIconProvider);
    engine.addImageProvider(QStringLiteral("wallpaper"), new WallpaperProvider);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Hypocrisy", "Shell");
    return app.exec();
}
