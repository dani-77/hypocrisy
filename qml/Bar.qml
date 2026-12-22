import QtQuick
import Hypocrisy

Window {
    id: bar

    required property string clockText

    readonly property int gap: 10
    readonly property int topGap: 8
    readonly property bool compact: width < 760

    x: screen.virtualX + gap
    y: screen.virtualY + topGap
    width: screen.width - 2 * gap
    height: 40
    title: "Hypocrisy"
    // wmd77 keeps the space free with reserve_top and tiles ordinary dock windows.
    flags: Qt.X11BypassWindowManagerHint | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    visible: true
    color: "transparent"

    Component.onCompleted: Qt.callLater(() => bar.lower())

    component Label: Text {
        textFormat: Text.PlainText
        color: Colors.fg
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 13
        anchors.verticalCenter: parent.verticalCenter
    }

    Rectangle {
        anchors.fill: parent
        radius: 12
        color: Colors.bg

        Flickable {
            id: workspaceStrip

            anchors.left: parent.left
            anchors.leftMargin: bar.gap
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, clockLabel.x - x - bar.gap)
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

        Label {
            id: clockLabel

            anchors.horizontalCenter: parent.horizontalCenter
            text: bar.clockText
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: bar.gap * 2
            height: parent.height
            spacing: bar.compact ? 12 : 26

            Label {
                visible: bar.width >= 700 && SystemStats.cpu >= 0
                text: "󰻠 " + SystemStats.cpu + "%"
            }

            Label {
                visible: bar.width >= 700 && SystemStats.memory >= 0
                text: "󰍛 " + SystemStats.memory + "%"
            }

            Label {
                visible: Volume.level >= 0
                text: (Volume.muted ? "󰝟 " : "󰕾 ") + Volume.level + "%"
                color: volumeHover.hovered ? Colors.magenta : Colors.fg

                Accessible.role: Accessible.Button
                Accessible.name: "Toggle mute"
                Accessible.onPressAction: Volume.toggleMute()

                HoverHandler { id: volumeHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: Volume.toggleMute() }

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
                    }
                }
            }
        }
    }
}
