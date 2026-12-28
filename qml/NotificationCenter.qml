// The notifications that have not been dismissed.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: history

    // The middle of the bell, from the left of the screen, or -1 for the right
    // side.
    property real center: -1
    property date now: new Date()
    readonly property int listHeight: Math.max(60, list.implicitHeight)

    boxX: Math.round(Math.max(10, Math.min(center < 0 ? targetScreen.width : center - boxWidth / 2,
                                           targetScreen.width - boxWidth - 10)))
    boxY: 56
    boxWidth: Math.min(420, targetScreen.width - 20)
    boxHeight: Math.min(listHeight + header.implicitHeight + 38, targetScreen.height - 72)
    title: "Hypocrisy Notification History"
    boxColor: Colors.bg
    borderColor: Colors.muted
    borderWidth: 1

    function toggleAt(position, output) {
        center = position;
        toggleOn(output);
    }

    function age(time) {
        const minutes = Math.floor((now - time) / 60000);
        if (minutes < 1)
            return "now";
        if (minutes < 60)
            return minutes + " min";
        return (time.toDateString() === now.toDateString() ? "" : time.toLocaleDateString(Qt.locale(), "ddd d MMM") + "  ")
            + time.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
    }

    onVisibleChanged: {
        Notifications.reading = visible;
        if (!visible)
            center = -1;
    }

    Timer {
        interval: 10000
        repeat: true
        running: history.visible
        triggeredOnStart: true
        onTriggered: history.now = new Date()
    }

    component HeaderButton: Rectangle {
        id: button

        required property string text
        property bool on: false
        signal clicked

        implicitWidth: label.implicitWidth + 20
        implicitHeight: 28
        radius: 7
        color: on ? Colors.magenta : buttonHover.hovered ? Colors.muted : Colors.bgHighlight

        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.onPressAction: clicked()

        Text {
            id: label

            anchors.centerIn: parent
            text: button.text
            textFormat: Text.PlainText
            color: button.on ? Colors.bg : Colors.fg
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 12
        }

        HoverHandler { id: buttonHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: button.clicked() }
    }

    RowLayout {
        id: header

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 8

        Text {
            Layout.fillWidth: true
            text: "Notifications"
            color: Colors.fg
            elide: Text.ElideRight
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 15
            font.bold: true
        }

        HeaderButton {
            text: (on ? "󰂛 " : "󰂚 ") + "Do not disturb"
            on: Notifications.doNotDisturb
            onClicked: Notifications.doNotDisturb = !Notifications.doNotDisturb
        }

        HeaderButton {
            visible: Notifications.history.length > 0
            text: "Clear"
            onClicked: Notifications.clear()
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: header.bottom
        anchors.topMargin: 26
        visible: Notifications.history.length === 0
        text: Notifications.active ? "Nothing new" : "Another program shows the notifications"
        color: Colors.fgDark
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 13
    }

    Flickable {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        anchors.margins: 10
        anchors.topMargin: 12
        clip: true
        contentHeight: list.implicitHeight
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: list

            width: parent.width

            Repeater {
                model: Notifications.history

                NotificationCard {
                    required property var modelData

                    width: list.width
                    entry: modelData
                    bodyLines: 8
                    age: history.age(modelData.time)
                    radius: 8
                }
            }
        }
    }
}
