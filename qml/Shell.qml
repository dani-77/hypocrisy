import QtQuick
import QtQml
import Hypocrisy

Item {
    id: shell

    property string clockText: ""

    function updateClock() {
        const now = new Date();
        clockText = now.toLocaleDateString(Qt.locale(), "ddd d MMM")
            + "  " + now.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
    }

    // A short interval keeps the clock right after suspend.
    Timer {
        interval: 1000
        repeat: true
        running: true
        triggeredOnStart: true
        onTriggered: shell.updateClock()
    }

    Launcher { id: launcher }
    SessionMenu { id: sessionMenu }
    WallpaperPicker { id: wallpaperPicker }
    Osd { id: osd }
    MusicPicker { id: musicPicker }
    TrayMenu { id: trayMenu }
    Dashboard {
        id: dashboard
        onMusicPickerRequested: screen => musicPicker.openOn(screen)
    }

    Instantiator {
        model: Application.screens

        delegate: Bar {
            id: bar

            required property var modelData

            screen: modelData
            clockText: shell.clockText
            launcherOpen: launcher.visible && launcher.targetScreen === modelData
            sessionOpen: sessionMenu.visible && sessionMenu.targetScreen === modelData
            popupOpen: [launcher, sessionMenu, dashboard, musicPicker, trayMenu]
                .some(menu => menu.visible && menu.targetScreen === modelData)
            onLauncherRequested: launcher.toggleOn(modelData)
            onSessionRequested: sessionMenu.toggleOn(modelData)
            onTrayMenuRequested: (item, center) => trayMenu.openFor(item, modelData, center + x - modelData.virtualX)
            onVolumeChanged: osd.present("volume")
        }
    }

    // The commands are listed in src/ipc.cpp.
    Connections {
        target: Ipc

        function onReceived(target, action, argument) {
            switch (target) {
            case "launcher":
                shell.control(launcher, action);
                break;
            case "dashboard":
                shell.control(dashboard, action);
                break;
            case "music":
                switch (action) {
                case "play-pause": Cmus.togglePlay(); break;
                case "next": Cmus.next(); break;
                case "previous": Cmus.previous(); break;
                default: shell.control(musicPicker, action);
                }
                break;
            case "session":
                shell.control(sessionMenu, action);
                break;
            case "wallpaper":
                switch (action) {
                case "set": Wallpaper.apply(argument); break;
                case "clear": Wallpaper.clear(); break;
                case "reload": Wallpaper.restore(); break;
                case "random": wallpaperPicker.applyRandom(); break;
                default: shell.control(wallpaperPicker, action);
                }
                break;
            case "volume":
                switch (action) {
                case "up": Volume.adjust(5); break;
                case "down": Volume.adjust(-5); break;
                case "mute": Volume.toggleMute(); break;
                }
                osd.present("volume");
                break;
            case "brightness":
                switch (action) {
                case "up": Brightness.adjust(5); break;
                case "down": Brightness.adjust(-5); break;
                case "show": Brightness.refresh(); break;
                }
                osd.present("brightness");
                break;
            }
        }
    }

    function control(menu, action) {
        switch (action) {
        case "open": menu.openOn(); break;
        case "close": menu.hide(); break;
        case "toggle": menu.toggleOn(); break;
        }
    }
}
