import QtQuick
import QtQuick.Controls.Basic
import Hypocrisy

Switch {
    id: control

    padding: 0
    implicitWidth: 40
    implicitHeight: 22
    contentItem: null
    indicator: Rectangle {
        implicitWidth: 40
        implicitHeight: 22
        radius: 11
        color: control.checked ? Colors.magenta : Colors.muted
        border.width: control.visualFocus ? 1 : 0
        border.color: Colors.fg

        Rectangle {
            x: control.checked ? parent.width - width - 3 : 3
            anchors.verticalCenter: parent.verticalCenter
            width: 16
            height: 16
            radius: 8
            color: control.checked ? Colors.bg : Colors.fg
        }
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
