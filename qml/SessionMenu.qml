import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: menu

    property int selected: 0
    property string error: ""
    // Where the pointer was when the menu opened under it.
    property var restingPointer: null
    readonly property var actions: [
        { label: "Lock", icon: "󰌾", color: Colors.blue, action: "lock" },
        { label: "Suspend", icon: "󰒲", color: Colors.yellow, action: "suspend" },
        { label: "Restart", icon: "󰑓", color: Colors.yellow, action: "reboot" },
        { label: "Shut down", icon: "󰐥", color: Colors.red, action: "poweroff" },
        { label: "Log out", icon: "󰍃", color: Colors.red, action: "logout" }
    ]

    boxWidth: 220
    boxHeight: choices.implicitHeight + 20
    title: "Hypocrisy Session"
    borderColor: Colors.red

    // A pointer that only happens to be there must not choose for the keyboard.
    function pointAt(index, position) {
        if (restingPointer === null)
            restingPointer = position;
        else if (restingPointer !== position)
            selected = index;
    }

    function activate(index) {
        error = "";
        hide();
        // Let the popup give up the keyboard and pointer before the locker starts.
        Qt.callLater(() => Session.run(actions[index].action));
    }

    onOpened: {
        selected = 0;
        restingPointer = null;
        choices.forceActiveFocus();
    }
    onVisibleChanged: if (!visible) error = ""

    Connections {
        target: Session
        function onFailed(action, message) {
            const label = menu.actions.find(entry => entry.action === action)?.label ?? action;
            menu.openOn(menu.targetScreen);
            menu.error = label + " failed" + (message ? "\n" + message : "");
        }
    }

    ColumnLayout {
        id: choices

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 10
        spacing: 4

        Keys.onUpPressed: menu.selected = (menu.selected - 1 + menu.actions.length) % menu.actions.length
        Keys.onDownPressed: menu.selected = (menu.selected + 1) % menu.actions.length
        Keys.onReturnPressed: menu.activate(menu.selected)
        Keys.onEnterPressed: menu.activate(menu.selected)

        Repeater {
            model: menu.actions

            Rectangle {
                id: choice

                required property int index
                required property var modelData

                Layout.fillWidth: true
                implicitHeight: 44
                radius: 6
                color: index === menu.selected ? Qt.alpha(modelData.color, 0.2) : "transparent"

                Accessible.role: Accessible.Button
                Accessible.name: modelData.label
                Accessible.onPressAction: menu.activate(index)

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 12

                    Text {
                        Layout.preferredWidth: 24
                        text: choice.modelData.icon
                        color: choice.modelData.color
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 22
                    }

                    Text {
                        Layout.fillWidth: true
                        text: choice.modelData.label
                        color: Colors.fg
                        font.family: "monospace"
                        font.pixelSize: 14
                    }
                }

                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                    onPointChanged: {
                        if (hovered)
                            menu.pointAt(choice.index, String(point.scenePosition));
                    }
                }
                TapHandler { onTapped: menu.activate(choice.index) }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: menu.error !== ""
            text: menu.error
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 4
            elide: Text.ElideRight
            color: Colors.red
            font.pixelSize: 12
        }
    }
}
