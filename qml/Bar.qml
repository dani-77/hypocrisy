import QtQuick
import Hypocrisy

Window {
    id: bar

    required property string clockText
    property bool launcherOpen: false
    property bool sessionOpen: false
    // Any menu, on this screen. Tooltips would cover it.
    property bool popupOpen: false
    // The overlay goes where the battery's tooltip would.
    property bool osdOpen: false
    property string powerProfileLabel: ""

    signal launcherRequested
    signal sessionRequested
    signal calendarRequested(real center)
    signal volumeChanged
    signal soundRequested(real center)
    signal notificationsRequested(real center)
    signal monitorRequested(string tab)
    signal trayMenuRequested(var item, real center)

    readonly property int gap: 10
    readonly property int topGap: 8
    readonly property bool managed: Dock.supported || LayerShell.active
    readonly property bool compact: width < 760

    x: screen.virtualX + gap
    y: screen.virtualY + topGap
    width: screen.width - 2 * gap
    height: 40
    title: "Hypocrisy"
    // As a dock, the window manager has to see it. Otherwise it stays out of the
    // way: wmd77 keeps the space free with reserve_top.
    flags: (managed ? 0 : Qt.X11BypassWindowManagerHint) | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    visible: false
    color: "transparent"

    Component.onCompleted: {
        reserve();
        visible = true;
        if (!managed)
            Qt.callLater(() => bar.lower());
    }

    onXChanged: Qt.callLater(reserve)
    onYChanged: Qt.callLater(reserve)
    onWidthChanged: Qt.callLater(reserve)

    function reserve() {
        if (LayerShell.active)
            LayerShell.panel(bar, gap, topGap);
        else if (Dock.supported)
            Dock.reserve(bar);
    }

    component Label: Text {
        textFormat: Text.PlainText
        color: Colors.fg
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 13
        anchors.verticalCenter: parent.verticalCenter
    }

    Rectangle {
        anchors.fill: parent
        radius: Colors.windowRadius
        color: Colors.bg

        Rectangle {
            id: launcherButton

            anchors.left: parent.left
            anchors.leftMargin: bar.gap
            anchors.verticalCenter: parent.verticalCenter
            width: 30
            height: 30
            radius: 7
            color: launcherHover.hovered || bar.launcherOpen ? Colors.blend(Colors.bg, Colors.magenta, 0.35) : Colors.bgHighlight

            Accessible.role: Accessible.Button
            Accessible.name: "Open application launcher"
            Accessible.onPressAction: bar.launcherRequested()

            Image {
                anchors.centerIn: parent
                width: 24
                height: 24
                source: "qrc:/hypocrisy/assets/logo-h.png"
                sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
            }

            HoverHandler { id: launcherHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: bar.launcherRequested() }
        }

        Rectangle {
            id: workspaceDivider

            anchors.left: launcherButton.right
            anchors.leftMargin: bar.gap
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: 22
            color: Colors.muted
        }

        Flickable {
            id: workspaceStrip

            anchors.left: workspaceDivider.right
            anchors.leftMargin: bar.gap
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, centerRow.x - x - bar.gap)
            height: 26
            clip: true
            contentWidth: workspaceRow.width
            contentHeight: height
            interactive: contentWidth > width
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds

            Row {
                id: workspaceRow
                spacing: 6

                Repeater {
                    model: Workspaces.count

                    Rectangle {
                        id: workspace

                        required property int index
                        readonly property bool selected: Workspaces.current === index
                        readonly property bool urgent: Workspaces.urgent[index] === 1
                        readonly property bool vacant: Workspaces.windowCounts[index] === 0
                        readonly property string label: Workspaces.names[index] || String(index + 1)

                        width: Math.max(26, Math.min(workspaceText.implicitWidth + 12, 100))
                        height: 26
                        radius: 6
                        color: selected ? Colors.blue : urgent ? Colors.red
                            : workspaceHover.hovered ? Colors.muted : Colors.bgHighlight
                        opacity: !selected && !urgent && vacant ? 0.4 : 1

                        Accessible.role: Accessible.Button
                        Accessible.name: "Workspace " + label
                        Accessible.onPressAction: Workspaces.select(index)

                        Label {
                            id: workspaceText

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: 6
                            anchors.rightMargin: 6
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            text: workspace.label
                            color: workspace.selected || workspace.urgent ? Colors.bg : Colors.fgDark
                            font.pixelSize: 14
                        }

                        HoverHandler { id: workspaceHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: Workspaces.select(workspace.index) }
                    }
                }
            }
        }

        Row {
            id: centerRow

            // In the middle, unless the tray needs the room.
            x: Math.min((parent.width - width) / 2, metrics.x - width - bar.gap * 2)
            height: parent.height
            spacing: bar.gap * 2

            Label {
                id: weatherLabel

                visible: Settings.values["bar/weather"] && bar.width >= 460 && Weather.summary !== ""
                text: Weather.summary

                HoverHandler { id: weatherHover }
            }

            Label {
                id: clockLabel

                readonly property real center: centerRow.x + x + width / 2

                text: bar.clockText
                color: clockHover.hovered ? Colors.magenta : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Open the calendar"
                Accessible.onPressAction: bar.calendarRequested(center)

                HoverHandler { id: clockHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: bar.calendarRequested(clockLabel.center) }
            }
        }

        Rectangle {
            id: sessionButton

            readonly property bool active: sessionHover.hovered || bar.sessionOpen

            anchors.right: parent.right
            anchors.rightMargin: bar.gap
            anchors.verticalCenter: parent.verticalCenter
            width: 30
            height: 30
            radius: 7
            color: active ? Colors.red : Colors.blend(Colors.bg, Colors.red, 0.30)

            Accessible.role: Accessible.Button
            Accessible.name: "Open session menu"
            Accessible.onPressAction: bar.sessionRequested()

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "⏻"
                color: sessionButton.active ? Colors.bg : Colors.red
                font.pixelSize: 16
            }

            HoverHandler { id: sessionHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: bar.sessionRequested() }
        }

        Rectangle {
            id: sessionDivider

            anchors.right: sessionButton.left
            anchors.rightMargin: bar.gap
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: 22
            color: Colors.muted
        }

        Row {
            id: metrics

            anchors.right: sessionDivider.left
            anchors.rightMargin: bar.gap
            height: parent.height
            spacing: bar.compact ? 12 : 26

            Tray {
                id: tray

                height: parent.height
                onMenuRequested: (item, center) => bar.trayMenuRequested(item, center)
            }

            Label {
                visible: Settings.values["bar/cpu"] && bar.width >= 700 && SystemStats.cpu >= 0
                text: "󰻠 " + SystemStats.cpu + "%"
                color: cpuHover.hovered ? Colors.magenta : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Open the CPU monitor"
                Accessible.onPressAction: bar.monitorRequested("cpu")

                HoverHandler { id: cpuHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: bar.monitorRequested("cpu") }
            }

            Label {
                visible: Settings.values["bar/memory"] && bar.width >= 700 && SystemStats.memory >= 0
                text: "󰍛 " + SystemStats.memory + "%"
                color: memoryHover.hovered ? Colors.magenta : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Open the memory monitor"
                Accessible.onPressAction: bar.monitorRequested("memory")

                HoverHandler { id: memoryHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: bar.monitorRequested("memory") }
            }

            Label {
                id: volumeLabel

                visible: Settings.values["bar/volume"] && Volume.level >= 0
                text: (Volume.muted ? "󰝟 " : "󰕾 ") + Volume.level + "%"
                color: volumeHover.hovered ? Colors.magenta : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Toggle mute"
                Accessible.onPressAction: Volume.toggleMute()

                HoverHandler { id: volumeHover; cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: {
                        Volume.toggleMute();
                        bar.volumeChanged();
                    }
                }

                TapHandler {
                    enabled: Mixer.supported
                    acceptedButtons: Qt.RightButton
                    onTapped: bar.soundRequested(metrics.x + volumeLabel.x + volumeLabel.width / 2)
                }

                // Drag up or down: 12 pixels are a step of 5%.
                DragHandler {
                    target: null
                    xAxis.enabled: false
                    property real handledY: 0
                    onActiveChanged: handledY = 0
                    onActiveTranslationChanged: {
                        if (!active)
                            return;
                        const steps = Math.trunc((handledY - activeTranslation.y) / 12);
                        if (steps === 0)
                            return;
                        handledY -= steps * 12;
                        Volume.adjust(steps * 5);
                        bar.volumeChanged();
                    }
                }
            }

            Label {
                visible: Settings.values["bar/network"]
                width: Math.min(implicitWidth, 200)
                elide: Text.ElideRight
                color: networkHover.hovered ? Colors.magenta : Colors.fg
                text: {
                    switch (Network.kind) {
                    case Network.Wired: return bar.compact ? "󰈀" : "󰈀 Wired";
                    case Network.Wireless:
                        return bar.compact ? "󰤨" : "󰤨 " + Network.name + " " + Network.strength + "%";
                    case Network.Other: return bar.compact ? "󰛳" : "󰛳 " + Network.name;
                    default: return bar.compact ? "󰤭" : "󰤭 Offline";
                    }
                }

                Accessible.role: Accessible.Button
                Accessible.name: "Open NetworkManager in a terminal"
                Accessible.onPressAction: Applications.runInTerminal(["nmtui"])

                HoverHandler { id: networkHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: Applications.runInTerminal(["nmtui"]) }
            }

            Label {
                id: batteryLabel

                readonly property bool charging: Battery.state === Battery.Charging

                visible: Settings.values["bar/battery"] && Battery.present
                text: (charging ? "󰂄 " : "󰁹 ") + Battery.level + "%"
                color: batteryHover.hovered && bar.powerProfileLabel ? Colors.magenta
                    : charging ? Colors.green : Battery.level < 20 ? Colors.red : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Change the power profile"
                Accessible.onPressAction: PowerProfile.cycle()

                HoverHandler {
                    id: batteryHover
                    cursorShape: bar.powerProfileLabel ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
                TapHandler { onTapped: PowerProfile.cycle() }
            }

            Label {
                id: bell

                function open() {
                    bar.notificationsRequested(metrics.x + x + width / 2);
                }

                visible: Notifications.active
                text: (Notifications.doNotDisturb ? "󰂛" : "󰂚") + (Notifications.unread ? " " + Notifications.unread : "")
                color: bellHover.hovered || Notifications.unread ? Colors.magenta
                    : Notifications.doNotDisturb ? Colors.fgDark : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Open the notifications"
                Accessible.onPressAction: open()

                HoverHandler { id: bellHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: bell.open() }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: Notifications.doNotDisturb = !Notifications.doNotDisturb
                }
            }
        }
    }

    function duration(seconds) {
        const minutes = Math.round(seconds / 60);
        const hours = Math.floor(minutes / 60);
        return hours > 0 ? hours + "h " + minutes % 60 + "min" : minutes + "min";
    }

    Tooltip {
        anchorCenter: metrics.x + batteryLabel.x + batteryLabel.width / 2
        visible: batteryHover.hovered && !bar.popupOpen && !bar.osdOpen
        text: summary + (bar.powerProfileLabel ? "\nPower profile: " + bar.powerProfileLabel : "")
        readonly property string summary: {
            const left = Battery.remaining > 0 ? bar.duration(Battery.remaining) : "";
            switch (Battery.state) {
            case Battery.Charging: return left ? left + " until full" : "Charging";
            case Battery.Discharging: return left ? left + " remaining" : "On battery";
            case Battery.Full: return "Fully charged";
            case Battery.PendingCharge: return "Plugged in, not charging";
            case Battery.PendingDischarge: return "On battery";
            case Battery.Empty: return "Empty";
            default: return "Unknown state";
            }
        }
    }

    Tooltip {
        anchorCenter: centerRow.x + weatherLabel.x + weatherLabel.width / 2
        visible: weatherHover.hovered && !bar.popupOpen
        text: Weather.place + "  " + Weather.summary
    }

    Tooltip {
        anchorCenter: metrics.x + tray.x + (tray.hoveredIcon ? tray.hoveredIcon.x + tray.hoveredIcon.width / 2 : 0)
        visible: tray.hoveredIcon !== null && text !== "" && !bar.popupOpen
        text: tray.hoveredIcon?.title ?? ""
    }

    component Tooltip: Window {
        id: tip

        required property real anchorCenter
        required property string text

        screen: bar.screen
        // Inside the screen.
        readonly property int left: Math.max(bar.gap, Math.min(
            bar.gap + anchorCenter - width / 2, screen.width - width - bar.gap))
        readonly property int top: bar.topGap + bar.height + bar.gap

        x: screen.virtualX + left
        y: screen.virtualY + top
        width: Math.min(Math.ceil(tipLabel.implicitWidth) + 24, screen.width - 2 * bar.gap)
        height: tipLabel.implicitHeight + 16
        title: "Hypocrisy Tooltip"
        Component.onCompleted: LayerShell.place(tip, left, top)
        onLeftChanged: LayerShell.place(tip, left, top)
        // layer-shell-qt does not take tooltips.
        flags: (LayerShell.active ? 0 : Qt.ToolTip) | Qt.X11BypassWindowManagerHint | Qt.WindowDoesNotAcceptFocus |
            Qt.WindowTransparentForInput
        color: "transparent"

        Rectangle {
            anchors.fill: parent
            radius: Math.min(8, Colors.windowRadius)
            color: Colors.bg
            border.color: Colors.muted

            Label {
                id: tipLabel

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                elide: Text.ElideRight
                text: tip.text
            }
        }
    }
}
