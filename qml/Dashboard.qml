// Quick-info dashboard, adapted from ATG and Utumno.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: dash

    signal musicPickerRequested(var screen)
    signal settingsRequested(var screen)

    readonly property string font: "JetBrainsMono Nerd Font"
    readonly property int fsize: 13
    readonly property color cardColor: Colors.blend(Colors.bg, Qt.color("white"), 0.04)
    readonly property color cardHoverColor: Colors.blend(Colors.bg, Qt.color("white"), 0.08)
    readonly property color mutedLabel: Colors.blend(Colors.muted, Colors.fgDark, 0.48)

    boxX: 10
    boxY: 58
    boxWidth: Math.min(460, targetScreen.width - 20)
    boxHeight: mainCol.implicitHeight + 32
    title: "Hypocrisy Dashboard"
    boxColor: Colors.bg
    borderColor: Colors.muted
    borderWidth: 1

    function percent(value) {
        return value >= 0 ? value + "%" : "N/A";
    }

    function openNetwork() {
        hide();
        Applications.runInTerminal(["nmtui"]);
    }

    function runSession(action) {
        hide();
        // Let the popup give up the keyboard and pointer before the locker starts.
        Qt.callLater(() => Session.run(action));
    }

    Timer {
        interval: 2000
        running: dash.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            SystemStats.refreshDetails();
            Cmus.refresh();
        }
    }

    component StatCard: Rectangle {
        id: statCard

        required property string icon
        required property color iconColor
        required property string value
        required property string label

        Layout.fillWidth: true
        implicitHeight: 78
        radius: 8
        color: dash.cardColor

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 2

            Text {
                text: statCard.icon
                textFormat: Text.PlainText
                font.family: dash.font
                font.pixelSize: 20
                color: statCard.iconColor
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: statCard.value
                textFormat: Text.PlainText
                font.family: dash.font
                font.pixelSize: dash.fsize + 1
                font.bold: true
                color: Colors.fgDark
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: statCard.label
                textFormat: Text.PlainText
                font.family: dash.font
                font.pixelSize: dash.fsize - 3
                color: dash.mutedLabel
                Layout.alignment: Qt.AlignHCenter
            }
        }
    }

    component TransportButton: Item {
        id: transportBtn

        required property string icon
        property int iconSize: 18
        signal clicked

        implicitWidth: 24
        implicitHeight: 24

        Accessible.role: Accessible.Button
        Accessible.onPressAction: clicked()

        Text {
            anchors.centerIn: parent
            text: transportBtn.icon
            textFormat: Text.PlainText
            font.family: dash.font
            font.pixelSize: transportBtn.iconSize
            color: btnHover.hovered ? Colors.magenta : Colors.fgDark
        }

        HoverHandler { id: btnHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: transportBtn.clicked() }
    }

    component SessionCard: Rectangle {
        id: sessCard

        required property string icon
        required property string label
        required property color accent
        property real hoverStrength: 0.20
        signal clicked

        Layout.fillWidth: true
        implicitHeight: 64
        radius: 8
        color: sessHover.hovered ? Colors.blend(Colors.bg, sessCard.accent, sessCard.hoverStrength) : dash.cardColor

        Accessible.role: Accessible.Button
        Accessible.name: sessCard.label
        Accessible.onPressAction: sessCard.clicked()

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 4

            Text {
                text: sessCard.icon
                textFormat: Text.PlainText
                font.family: dash.font
                font.pixelSize: 20
                color: sessCard.accent
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: sessCard.label
                textFormat: Text.PlainText
                font.family: dash.font
                font.pixelSize: dash.fsize - 2
                color: Colors.fgDark
                Layout.alignment: Qt.AlignHCenter
            }
        }

        HoverHandler { id: sessHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: sessCard.clicked() }
    }

    ColumnLayout {
        id: mainCol

        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        // System cards: CPU, RAM, TEMP, DISK
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            StatCard {
                icon: ""
                iconColor: Colors.yellow
                value: dash.percent(SystemStats.cpu)
                label: "CPU"
            }

            StatCard {
                icon: ""
                iconColor: Colors.cyanAccent
                value: dash.percent(SystemStats.memory)
                label: "RAM"
            }

            StatCard {
                icon: "󰔏"
                iconColor: Colors.red
                value: SystemStats.temperature >= 0 ? SystemStats.temperature + "°C" : "N/A"
                label: "TEMP"
            }

            StatCard {
                icon: "󰋊"
                iconColor: Colors.blue
                value: dash.percent(SystemStats.disk)
                label: "DISK"
            }
        }

        // Weather
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 56
            radius: 8
            color: dash.cardColor

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Text {
                    text: "󰖐"
                    textFormat: Text.PlainText
                    font.family: dash.font
                    font.pixelSize: 22
                    color: Colors.blue
                }

                Text {
                    Layout.fillWidth: true
                    text: Weather.summary ? Weather.place + "  " + Weather.summary
                        : Weather.failed ? "Weather unavailable" : "Loading weather"
                    textFormat: Text.PlainText
                    font.family: dash.font
                    font.pixelSize: dash.fsize
                    color: Colors.fgDark
                    elide: Text.ElideRight
                }
            }
        }

        // cmus controls
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 56
            radius: 8
            color: dash.cardColor

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                Text {
                    text: "󰎈"
                    textFormat: Text.PlainText
                    font.family: dash.font
                    font.pixelSize: 22
                    color: Colors.magenta
                }

                RowLayout {
                    visible: Cmus.running
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: Cmus.track || "—"
                        textFormat: Text.PlainText
                        font.family: dash.font
                        font.pixelSize: dash.fsize
                        color: Colors.fgDark
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        spacing: 2

                        TransportButton {
                            icon: "󰑟"
                            iconSize: 16
                            Accessible.name: "Previous album"
                            onClicked: Cmus.skipAlbum(-1)
                        }

                        TransportButton {
                            icon: "󰒮"
                            Accessible.name: "Previous track"
                            onClicked: Cmus.previous()
                        }

                        TransportButton {
                            icon: Cmus.playing ? "󰏤" : "󰐊"
                            Accessible.name: "Play or pause"
                            onClicked: Cmus.togglePlay()
                        }

                        TransportButton {
                            icon: "󰒭"
                            Accessible.name: "Next track"
                            onClicked: Cmus.next()
                        }

                        TransportButton {
                            icon: "󰈑"
                            iconSize: 16
                            Accessible.name: "Next album"
                            onClicked: Cmus.skipAlbum(1)
                        }
                    }
                }

                Item {
                    visible: !Cmus.running
                    Layout.fillWidth: true
                    implicitHeight: startRow.implicitHeight

                    Accessible.role: Accessible.Button
                    Accessible.name: "Start cmus"
                    Accessible.onPressAction: Cmus.start()

                    RowLayout {
                        id: startRow
                        anchors.fill: parent
                        spacing: 8

                        Text {
                            text: "󰐊"
                            textFormat: Text.PlainText
                            font.family: dash.font
                            font.pixelSize: 16
                            color: startHover.hovered ? Colors.magenta : Colors.fgDark
                        }

                        Text {
                            text: "Start cmus"
                            textFormat: Text.PlainText
                            font.family: dash.font
                            font.pixelSize: dash.fsize
                            color: startHover.hovered ? Colors.magenta : Colors.fgDark
                        }

                        Item { Layout.fillWidth: true }
                    }

                    HoverHandler { id: startHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: Cmus.start() }
                }

                TransportButton {
                    icon: "󰍉"
                    iconSize: 16
                    Accessible.name: "Browse albums"
                    onClicked: {
                        const output = dash.targetScreen;
                        dash.hide();
                        Qt.callLater(() => dash.musicPickerRequested(output));
                    }
                }
            }
        }

        // Any other player
        Rectangle {
            Layout.fillWidth: true
            visible: Mpris.available
            implicitHeight: 56
            radius: 8
            color: dash.cardColor

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                Text {
                    visible: cover.status !== Image.Ready
                    text: "󰐌"
                    textFormat: Text.PlainText
                    font.family: dash.font
                    font.pixelSize: 22
                    color: Colors.blue
                }

                Image {
                    id: cover

                    visible: status === Image.Ready
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 32
                    source: Mpris.cover
                    sourceSize: Qt.size(64, 64)
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    Text {
                        Layout.fillWidth: true
                        text: Mpris.track
                        textFormat: Text.PlainText
                        font.family: dash.font
                        font.pixelSize: dash.fsize
                        color: Colors.fgDark
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: Mpris.player !== Mpris.track
                        text: Mpris.player
                        textFormat: Text.PlainText
                        font.family: dash.font
                        font.pixelSize: dash.fsize - 3
                        color: dash.mutedLabel
                        elide: Text.ElideRight
                    }
                }

                RowLayout {
                    spacing: 2

                    TransportButton {
                        icon: "󰒮"
                        enabled: Mpris.canGoPrevious
                        opacity: enabled ? 1 : 0.35
                        Accessible.name: "Previous track in " + Mpris.player
                        onClicked: Mpris.previous()
                    }

                    TransportButton {
                        icon: Mpris.playing ? "󰏤" : "󰐊"
                        Accessible.name: "Play or pause " + Mpris.player
                        onClicked: Mpris.togglePlay()
                    }

                    TransportButton {
                        icon: "󰒭"
                        enabled: Mpris.canGoNext
                        opacity: enabled ? 1 : 0.35
                        Accessible.name: "Next track in " + Mpris.player
                        onClicked: Mpris.next()
                    }
                }
            }
        }

        // Network (nmtui)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 56
            radius: 8
            color: netHover.hovered ? dash.cardHoverColor : dash.cardColor

            Accessible.role: Accessible.Button
            Accessible.name: "Open NetworkManager in a terminal"
            Accessible.onPressAction: dash.openNetwork()

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Text {
                    text: Network.kind === Network.Wired ? "󰈀" : Network.kind === Network.Offline ? "󰤮"
                        : Network.kind === Network.Other ? "󰛳" : "󰖩"
                    textFormat: Text.PlainText
                    font.family: dash.font
                    font.pixelSize: 22
                    color: Colors.fgDark
                }

                Text {
                    Layout.fillWidth: true
                    text: Network.kind === Network.Offline ? "Network configuration" : "Connected to " + Network.name
                    textFormat: Text.PlainText
                    font.family: dash.font
                    font.pixelSize: dash.fsize
                    color: Colors.fgDark
                    elide: Text.ElideRight
                }
            }

            HoverHandler { id: netHover; cursorShape: Qt.PointingHandCursor }
            TapHandler {
                onTapped: dash.openNetwork()
            }
        }

        // Session actions
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            SessionCard {
                icon: "󰒓"
                label: "Settings"
                accent: Colors.magenta
                onClicked: {
                    const output = dash.targetScreen;
                    dash.hide();
                    Qt.callLater(() => dash.settingsRequested(output));
                }
            }

            SessionCard {
                icon: "󰌾"
                label: "Lock"
                accent: Colors.blue
                onClicked: dash.runSession("lock")
            }

            SessionCard {
                icon: "󰍃"
                label: "Log Out"
                accent: Colors.muted
                hoverStrength: 0.50
                onClicked: dash.runSession("logout")
            }

            SessionCard {
                icon: "󰑓"
                label: "Reboot"
                accent: Colors.yellow
                onClicked: dash.runSession("reboot")
            }

            SessionCard {
                icon: "󰐥"
                label: "Power Off"
                accent: Colors.red
                onClicked: dash.runSession("poweroff")
            }
        }
    }
}
