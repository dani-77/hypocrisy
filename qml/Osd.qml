import QtQuick
import QtQuick.Layouts
import Hypocrisy

// Volume, brightness, power profile and low battery overlay.
Window {
    id: osd

    property string mode: "volume"
    // Then the battery stays on the overlay, and comes back after the others.
    property bool batteryCritical: false
    readonly property string profileLabel: {
        switch (PowerProfile.current) {
        case "performance": return "Performance";
        case "balanced": return "Balanced";
        case "power-saver": return "Power saver";
        default: return "";
        }
    }
    readonly property bool muted: mode === "volume" && Volume.muted
    readonly property var profile: {
        switch (PowerProfile.current) {
        case "performance": return { icon: "󰓅", level: 100, color: Colors.red };
        case "balanced": return { icon: "󰗑", level: 67, color: Colors.blue };
        case "power-saver": return { icon: "󰌪", level: 33, color: Colors.green };
        default: return { icon: "󰗑", level: -1, color: Colors.muted };
        }
    }
    readonly property int level: mode === "power" ? profile.level
        : mode === "battery" ? Battery.level
        : mode === "brightness" ? Brightness.level : Volume.level
    readonly property color accent: mode === "power" ? profile.color
        : mode === "battery" ? (Battery.level <= Math.max(5, Settings.values["battery/critical"]) ? Colors.red : Colors.yellow)
        : mode === "brightness" ? Colors.yellow : muted ? Colors.red : Colors.magenta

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

    function dropBattery() {
        if (mode === "battery")
            hide();
    }

    Timer {
        id: dismiss
        interval: osd.mode === "battery" ? 5000 : 2500
        onTriggered: {
            if (osd.batteryCritical)
                osd.mode = "battery";
            else
                osd.hide();
        }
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
                text: osd.mode === "power" ? osd.profile.icon : osd.mode === "battery" ? "󰂃" : osd.mode === "brightness" ? "󰃠" : osd.muted ? "󰝟" : "󰕾"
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
                text: osd.mode === "power" ? osd.profileLabel
                    : osd.mode === "battery" ? "Battery " + osd.level + "%" : osd.muted ? "Muted" : osd.level + "%"
                color: Colors.fg
                font.family: "monospace"
                font.pixelSize: 13
            }
        }
    }
}
