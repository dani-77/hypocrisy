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

    signal opened

    screen: targetScreen
    x: targetScreen.virtualX + Math.round((targetScreen.width - width) / 2)
    y: targetScreen.virtualY + Math.round((targetScreen.height - height) / 2)
    flags: Qt.Popup | Qt.X11BypassWindowManagerHint | Qt.FramelessWindowHint
    color: "transparent"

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
        if (!activationPending)
            return;
        activationPending = false;
        // Let X11 process the first frame's window events before taking focus.
        activateAfterFrame.start();
    }

    onVisibleChanged: {
        if (!visible) {
            activationPending = false;
            activateAfterFrame.stop();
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
        anchors.fill: parent
        radius: Colors.windowRadius
        color: Colors.bgDark
        border.width: 2
        focus: true
        Keys.onEscapePressed: menu.hide()
    }
}
