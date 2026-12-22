import QtQuick
import Hypocrisy

// A popup that takes the keyboard, and closes on Escape or a click outside.
Window {
    id: menu

    property var targetScreen: Application.screens[0]
    default property alias content: box.data
    property alias borderColor: box.border.color
    property alias borderWidth: box.border.width
    property alias boxColor: box.color
    property bool activationPending: false

    // Inside the screen. On X11 the window is the box; on Wayland it covers the
    // screen, so that a click outside the box arrives here.
    property real boxX: Math.round((targetScreen.width - boxWidth) / 2)
    property real boxY: Math.round((targetScreen.height - boxHeight) / 2)
    required property real boxWidth
    required property real boxHeight

    signal opened

    screen: targetScreen
    x: targetScreen.virtualX + (LayerShell.active ? 0 : boxX)
    y: targetScreen.virtualY + (LayerShell.active ? 0 : boxY)
    width: LayerShell.active ? targetScreen.width : boxWidth
    height: LayerShell.active ? targetScreen.height : boxHeight
    flags: LayerShell.active ? Qt.FramelessWindowHint
        : Qt.Popup | Qt.X11BypassWindowManagerHint | Qt.FramelessWindowHint
    color: "transparent"

    Component.onCompleted: LayerShell.cover(menu)

    function openOn(output) {
        if (visible)
            return;
        targetScreen = output ?? Application.screens[0];
        activationPending = true;
        show();
        box.forceActiveFocus();
        opened();
    }

    function toggleOn(output) {
        if (visible)
            hide();
        else
            openOn(output);
    }

    onFrameSwapped: {
        // On Wayland the compositor gives it the keyboard.
        if (!activationPending || LayerShell.active)
            return;
        activationPending = false;
        // Let X11 process the first frame's window events before taking focus.
        activateAfterFrame.start();
    }

    onVisibleChanged: {
        if (!visible) {
            activationPending = false;
            activateAfterFrame.stop();
            if (!LayerShell.active)
                PopupGrab.release(menu);
        }
    }

    readonly property Timer activateAfterFrame: Timer {
        interval: 0
        onTriggered: {
            if (menu.visible) {
                menu.requestActivate();
                PopupGrab.take(menu);
            }
        }
    }

    // With the pointer grabbed, clicks anywhere on the screen arrive here.
    MouseArea {
        parent: menu.contentItem
        anchors.fill: parent
        anchors.margins: -32000
        z: -1
        acceptedButtons: Qt.AllButtons
        onPressed: mouse => {
            if (!box.contains(mapToItem(box, mouse.x, mouse.y)))
                menu.hide();
        }
    }

    Rectangle {
        id: box

        parent: menu.contentItem
        x: LayerShell.active ? menu.boxX : 0
        y: LayerShell.active ? menu.boxY : 0
        width: menu.boxWidth
        height: menu.boxHeight
        radius: Colors.windowRadius
        color: Colors.bgDark
        border.width: 2
        focus: true
        Keys.onEscapePressed: menu.hide()
    }
}
