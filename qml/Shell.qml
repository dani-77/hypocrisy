import QtQuick
import QtQml
import Hypocrisy

Item {
    id: shell

    property string clockText: ""

    function updateClock() {
        const now = new Date();
        clockText = now.toLocaleDateString(Qt.locale(), "ddd d MMM")
            + "  " + Settings.time(now);
    }

    // A short interval keeps the clock right after suspend.
    Timer {
        interval: 1000
        repeat: true
        running: true
        triggeredOnStart: true
        onTriggered: shell.updateClock()
    }

    // One at a time: a command can open a menu while another is open.
    function closeOthers(opened) {
        for (const menu of [launcher, sessionMenu, wallpaperPicker, musicPicker, trayMenu, dashboard, systemMonitor, calendar, soundPanel, notificationCenter, settingsPanel]) {
            if (menu !== opened)
                menu.hide();
        }
    }

    Launcher {
        id: launcher
        onOpened: shell.closeOthers(launcher)
        onMenuRequested: (name, screen) => {
            const menus = { session: sessionMenu, dashboard: dashboard, music: musicPicker,
                            monitor: systemMonitor, calendar: calendar, sound: soundPanel,
                            notifications: notificationCenter, settings: settingsPanel, wallpaper: wallpaperPicker };
            menus[name].openOn(screen);
        }
    }
    SessionMenu { id: sessionMenu; onOpened: shell.closeOthers(sessionMenu) }
    WallpaperPicker { id: wallpaperPicker; onOpened: shell.closeOthers(wallpaperPicker) }
    Osd { id: osd; batteryCritical: batteryAlert.critical }
    MediaKeys { id: mediaKeys }
    BatteryAlert {
        id: batteryAlert
        onRaised: osd.present("battery")
        onCleared: osd.dropBattery()
    }
    MusicPicker { id: musicPicker; onOpened: shell.closeOthers(musicPicker) }
    SystemMonitor { id: systemMonitor; onOpened: shell.closeOthers(systemMonitor) }
    Calendar { id: calendar; onOpened: shell.closeOthers(calendar) }
    SoundPanel { id: soundPanel; onOpened: shell.closeOthers(soundPanel) }
    NotificationCenter { id: notificationCenter; onOpened: shell.closeOthers(notificationCenter) }
    NotificationBanners { osdOpen: osd.visible }
    SettingsPanel {
        id: settingsPanel
        onOpened: shell.closeOthers(settingsPanel)
        onWallpaperRequested: screen => wallpaperPicker.openOn(screen)
    }
    TrayMenu { id: trayMenu; onOpened: shell.closeOthers(trayMenu) }
    Dashboard {
        id: dashboard
        onOpened: shell.closeOthers(dashboard)
        onMusicPickerRequested: screen => musicPicker.openOn(screen)
        onSettingsRequested: screen => settingsPanel.openOn(screen)
    }

    Instantiator {
        model: LayerShell.active ? Application.screens : []

        delegate: Background {
            required property var modelData

            screen: modelData
        }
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
            popupOpen: [launcher, sessionMenu, dashboard, musicPicker, trayMenu, systemMonitor, calendar, soundPanel, notificationCenter, settingsPanel]
                .some(menu => menu.visible && menu.targetScreen === modelData)
            onLauncherRequested: launcher.toggleOn(modelData)
            onSessionRequested: sessionMenu.toggleOn(modelData)
            onCalendarRequested: center => calendar.toggleAt(center + x - modelData.virtualX, modelData)
            onSoundRequested: center => soundPanel.toggleAt(center + x - modelData.virtualX, modelData)
            onNotificationsRequested: center => notificationCenter.toggleAt(center + x - modelData.virtualX, modelData)
            onTrayMenuRequested: (item, center) => trayMenu.openFor(item, modelData, center + x - modelData.virtualX)
            osdOpen: osd.visible && osd.screen === modelData
            powerProfileLabel: osd.profileLabel
            onVolumeChanged: osd.present("volume")
            onMonitorRequested: tab => systemMonitor.toggleTab(tab, modelData)
        }
    }

    Connections {
        target: PowerProfile

        function onCycled() {
            osd.present("power");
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
            case "calendar":
                shell.control(calendar, action);
                break;
            case "sound":
                shell.control(soundPanel, action);
                break;
            case "notifications":
                switch (action) {
                case "clear": Notifications.clear(); break;
                case "dnd": Notifications.doNotDisturb = !Notifications.doNotDisturb; break;
                default: shell.control(notificationCenter, action);
                }
                break;
            case "settings":
                shell.control(settingsPanel, action);
                break;
            case "music":
                switch (action) {
                case "play-pause":
                case "next":
                case "previous": mediaKeys.press(action); break;
                default: shell.control(musicPicker, action);
                }
                break;
            case "monitor":
                shell.control(systemMonitor, action);
                break;
            case "power":
                if (action === "cycle")
                    PowerProfile.cycle();
                else
                    osd.present("power");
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
