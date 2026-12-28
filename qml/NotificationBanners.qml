import QtQuick
import Hypocrisy

// New notifications, in a corner of the screen. All in one window, without
// space between them: it would be black without a compositor.
Window {
    id: banners

    // The overlay goes in the same corner.
    property bool osdOpen: false
    readonly property bool wanted: Notifications.banners.length > 0

    screen: Application.screens[0]
    width: Math.min(380, screen.width - 20)
    height: Math.max(1, Math.min(list.implicitHeight + 2, screen.height - 132))
    readonly property string corner: Settings.values["notifications/corner"]
    readonly property int left: corner.endsWith("left") ? 10 : screen.width - width - 10
    readonly property int top: corner.startsWith("bottom") ? screen.height - height - 10
        : osdOpen && corner === "top-right" ? 122 : 58

    x: screen.virtualX + left
    y: screen.virtualY + top
    flags: Qt.X11BypassWindowManagerHint | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    title: "Hypocrisy Notifications"
    color: "transparent"

    Component.onCompleted: LayerShell.place(banners, left, top)
    onLeftChanged: LayerShell.place(banners, left, top)
    onTopChanged: LayerShell.place(banners, left, top)
    // Not with a binding: without a window around it, Qt ignores it.
    onWantedChanged: {
        if (wanted) {
            show();
            raise();
        } else {
            hide();
            Notifications.held = false;
        }
    }

    HoverHandler { onHoveredChanged: Notifications.held = hovered }

    Rectangle {
        anchors.fill: parent
        radius: Colors.windowRadius
        color: Colors.bg
        border.color: Colors.muted

        Column {
            id: list

            x: 1
            y: 1
            width: parent.width - 2

            Repeater {
                model: Notifications.banners

                Column {
                    id: banner

                    required property int index
                    required property var modelData

                    width: list.width

                    Rectangle {
                        width: parent.width
                        height: 1
                        visible: banner.index > 0
                        color: Colors.muted
                    }
                    NotificationCard {
                        width: parent.width
                        entry: banner.modelData
                        radius: Colors.windowRadius
                    }
                }
            }
        }
    }
}
