import QtQuick
import QtQuick.Layouts
import Hypocrisy

// One notification, on the screen or in the history.
Rectangle {
    id: card

    // From Notifications.
    required property var entry
    property int bodyLines: 4
    // When it came, for the history.
    property string age: ""

    implicitHeight: content.implicitHeight + 24
    color: area.containsMouse ? Colors.blend(Colors.bg, Qt.color("white"), 0.06) : Colors.bg

    Accessible.role: Accessible.Notification
    Accessible.name: entry.summary
    Accessible.description: entry.body

    component Label: Text {
        textFormat: Text.PlainText
        color: Colors.fg
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 13
        elide: Text.ElideRight
    }

    // Mouse areas, so that a click on a button is not one on the card.
    MouseArea {
        id: area

        anchors.fill: parent
        hoverEnabled: true
        onClicked: Notifications.activate(card.entry.id)
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 8
        width: 3
        radius: 2
        visible: card.entry.urgent
        color: Colors.red
    }

    RowLayout {
        id: content

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        anchors.leftMargin: 18
        spacing: 12

        Image {
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            visible: card.entry.icon !== ""
            source: card.entry.icon
            sourceSize: Qt.size(72, 72)
            fillMode: Image.PreserveAspectFit
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 3

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: card.entry.app + (card.age ? (card.entry.app ? "  ·  " : "") + card.age : "")
                    color: Colors.blend(Colors.muted, Colors.fgDark, 0.48)
                    font.pixelSize: 11
                }

                Label {
                    text: "󰅖"
                    color: closeArea.containsMouse ? Colors.red : Colors.fgDark

                    Accessible.role: Accessible.Button
                    Accessible.name: "Dismiss"
                    Accessible.onPressAction: Notifications.dismiss(card.entry.id)

                    MouseArea {
                        id: closeArea

                        anchors.fill: parent
                        anchors.margins: -8
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Notifications.dismiss(card.entry.id)
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                visible: text !== ""
                text: card.entry.summary
                font.bold: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
            }

            Label {
                Layout.fillWidth: true
                visible: text !== ""
                text: card.entry.body
                color: Colors.fgDark
                font.pixelSize: 12
                wrapMode: Text.Wrap
                maximumLineCount: card.bodyLines
            }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: 4
                visible: card.entry.actions.length > 0
                spacing: 6

                Repeater {
                    model: card.entry.actions

                    Rectangle {
                        id: action

                        required property var modelData

                        width: Math.min(actionLabel.implicitWidth + 20, 200)
                        height: 26
                        radius: 6
                        color: actionArea.containsMouse ? Colors.blend(Colors.bg, Colors.magenta, 0.35) : Colors.bgHighlight

                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.label
                        Accessible.onPressAction: Notifications.invoke(card.entry.id, modelData.key)

                        Label {
                            id: actionLabel

                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: Text.AlignVCenter
                            text: action.modelData.label
                            font.pixelSize: 12
                        }

                        MouseArea {
                            id: actionArea

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: Notifications.invoke(card.entry.id, action.modelData.key)
                        }
                    }
                }
            }
        }
    }
}
