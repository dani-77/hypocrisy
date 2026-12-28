// The sound devices, and the volume of each program.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: panel

    readonly property string font: "JetBrainsMono Nerd Font"
    readonly property color cardColor: Colors.blend(Colors.bg, Qt.color("white"), 0.04)
    // The middle of the volume in the bar, from the left of the screen, or -1 for
    // the right side.
    property real center: -1

    boxX: Math.round(Math.max(10, Math.min(center < 0 ? targetScreen.width : center - boxWidth / 2,
                                           targetScreen.width - boxWidth - 10)))
    boxY: 56
    boxWidth: Math.min(400, targetScreen.width - 20)
    boxHeight: Math.min(content.implicitHeight + 32, targetScreen.height - 72)
    title: "Hypocrisy Sound"
    boxColor: Colors.bg
    borderColor: Colors.muted
    borderWidth: 1

    function toggleAt(position, output) {
        center = position;
        toggleOn(output);
    }

    onVisibleChanged: {
        Mixer.active = visible;
        if (!visible)
            center = -1;
    }

    component Label: Text {
        textFormat: Text.PlainText
        color: Colors.fgDark
        font.family: panel.font
        font.pixelSize: 13
        elide: Text.ElideRight
    }

    // Mute, level and percentage of { id, level, muted }.
    component LevelRow: RowLayout {
        id: level

        required property int kind
        required property var entry
        property string label
        property bool microphone: false
        readonly property bool muted: entry?.muted ?? false

        Layout.fillWidth: true
        spacing: 10

        Label {
            Layout.preferredWidth: 18
            text: level.microphone ? (level.muted ? "󰍭" : "󰍬") : level.muted ? "󰝟" : "󰕾"
            color: level.muted ? Colors.red : muteHover.hovered ? Colors.magenta : Colors.fg
            font.pixelSize: 18

            Accessible.role: Accessible.Button
            Accessible.name: (level.muted ? "Unmute " : "Mute ") + level.label
            Accessible.onPressAction: level.toggleMute()

            HoverHandler { id: muteHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: level.toggleMute() }
        }

        LevelSlider {
            Layout.fillWidth: true
            from: 0
            to: 100
            stepSize: 1
            value: level.entry?.level ?? 0
            accent: level.muted ? Colors.fgDark : Colors.magenta
            onMoved: Mixer.setLevel(level.kind, level.entry.id, Math.round(value))

            Accessible.name: "Volume of " + level.label
        }

        Label {
            Layout.preferredWidth: 38
            horizontalAlignment: Text.AlignRight
            text: (level.entry?.level ?? 0) + "%"
        }

        function toggleMute() {
            Mixer.setMuted(kind, entry.id, !muted);
        }
    }

    component Section: Rectangle {
        default property alias content: column.data
        property string heading

        Layout.fillWidth: true
        implicitHeight: column.implicitHeight + 24
        radius: 8
        color: panel.cardColor

        ColumnLayout {
            id: column

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 12
            spacing: 8

            Label {
                text: parent.parent.heading
                color: Colors.blend(Colors.muted, Colors.fgDark, 0.48)
                font.pixelSize: 11
            }
        }
    }

    // The level of the default device, and the others to change to.
    component DeviceSection: Section {
        id: section

        required property int kind
        required property var devices
        readonly property var current: devices.find(device => device.isDefault) ?? null

        visible: devices.length > 0

        LevelRow {
            visible: section.current !== null
            kind: section.kind
            entry: section.current
            label: section.current?.name ?? ""
            microphone: section.kind === Mixer.Input
        }

        // By number, so that a new level does not make the rows again.
        Repeater {
            model: section.devices.length

            Rectangle {
                id: row

                required property int index
                readonly property var device: section.devices[index] ?? null
                readonly property bool selected: device?.isDefault ?? false

                Layout.fillWidth: true
                implicitHeight: 30
                radius: 6
                color: rowHover.hovered && !selected ? Colors.bgHighlight : "transparent"

                Accessible.role: Accessible.RadioButton
                Accessible.name: device?.name ?? ""
                Accessible.checked: selected
                Accessible.onPressAction: choose()

                function choose() {
                    if (!selected)
                        Mixer.setDefault(section.kind, device.id);
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    spacing: 10

                    Label {
                        text: row.selected ? "󰐾" : "󰄰"
                        color: row.selected ? Colors.magenta : Colors.fgDark
                    }
                    Label {
                        Layout.fillWidth: true
                        text: row.device?.name ?? ""
                        color: row.selected ? Colors.fg : Colors.fgDark
                    }
                }

                HoverHandler { id: rowHover; cursorShape: row.selected ? Qt.ArrowCursor : Qt.PointingHandCursor }
                TapHandler { onTapped: row.choose() }
            }
        }
    }

    Flickable {
        anchors.fill: parent
        anchors.margins: 16
        clip: true
        contentHeight: content.implicitHeight
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: content

            width: parent.width
            spacing: 10

            Label {
                Layout.fillWidth: true
                visible: !Mixer.available
                horizontalAlignment: Text.AlignHCenter
                text: Mixer.supported ? "No sound server" : "Not available on this system"
            }

            DeviceSection {
                heading: "Output"
                kind: Mixer.Output
                devices: Mixer.outputs
            }

            DeviceSection {
                heading: "Input"
                kind: Mixer.Input
                devices: Mixer.inputs
            }

            Section {
                heading: "Programs"
                visible: Mixer.streams.length > 0

                Repeater {
                    model: Mixer.streams.length

                    ColumnLayout {
                        id: stream

                        required property int index
                        readonly property var entry: Mixer.streams[index] ?? null

                        Layout.fillWidth: true
                        spacing: 0

                        Label {
                            Layout.fillWidth: true
                            text: (stream.entry?.name ?? "") + (stream.entry?.detail ? "  " + stream.entry.detail : "")
                        }
                        LevelRow {
                            kind: Mixer.Stream
                            entry: stream.entry
                            label: stream.entry?.name ?? ""
                        }
                    }
                }
            }
        }
    }
}
