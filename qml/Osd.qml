import QtQuick
import QtQuick.Layouts
import Hypocrisy

// Volume and brightness overlay.
Window {
    id: osd

    property string mode: "volume"
    readonly property bool muted: mode === "volume" && Volume.muted
    readonly property int level: mode === "brightness" ? Brightness.level : Volume.level
    readonly property color accent: mode === "brightness" ? Colors.yellow : muted ? Colors.red : Colors.magenta

    screen: Application.screens[0]
    width: 300
    height: 56
    readonly property int left: screen.width - width - 10
    readonly property int top: 58

    x: screen.virtualX + left
    y: screen.virtualY + top
    flags: Qt.X11BypassWindowManagerHint | Qt.FramelessWindowHint |
        Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
    title: "Hypocrisy OSD"
    color: "transparent"

    Component.onCompleted: LayerShell.place(osd, left, top)
    onLeftChanged: LayerShell.place(osd, left, top)

    function present(what) {
        mode = what;
        if (level < 0)
            return;
        show();
        raise();
        dismiss.restart();
    }

    Timer {
        id: dismiss
        interval: 2500
        onTriggered: osd.hide()
    }

    Rectangle {
        anchors.fill: parent
        radius: Colors.windowRadius
        color: Colors.bg
        border.color: Colors.muted

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 14

            Text {
                text: osd.mode === "brightness" ? "󰃠" : osd.muted ? "󰝟" : "󰕾"
                color: osd.accent
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 22
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 8
                radius: height / 2
                color: Colors.bgHighlight

                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, osd.level / 100))
                    height: parent.height
                    radius: parent.radius
                    color: osd.accent
                }
            }

            Text {
                text: osd.muted ? "Muted" : osd.level + "%"
                color: Colors.fg
                font.family: "monospace"
                font.pixelSize: 13
            }
        }
    }
}
