import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: launcher

    property var results: []

    boxWidth: Math.min(560, targetScreen.width - 20)
    boxHeight: Math.min(420, targetScreen.height - 20)
    title: "Hypocrisy Launcher"
    boxColor: Colors.bg
    borderColor: Colors.magenta

    function refresh() {
        results = Applications.search(search.text);
        resultsList.currentIndex = 0;
        resultsList.positionViewAtBeginning();
    }

    function moveSelection(delta) {
        if (results.length)
            resultsList.currentIndex = (resultsList.currentIndex + delta + results.length) % results.length;
    }

    function launch(index) {
        const app = results[index];
        if (!app)
            return;
        hide();
        Applications.launch(app.id);
    }

    onOpened: {
        search.clear();
        refresh();
        search.forceActiveFocus();
    }

    Connections {
        target: Applications
        function onChanged() {
            if (launcher.visible)
                launcher.refresh();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 44
            radius: 8
            color: Colors.bgDark
            border.color: search.activeFocus ? Colors.magenta : Colors.muted

            TextInput {
                id: search

                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: Colors.fg
                selectionColor: Colors.magenta
                selectedTextColor: Colors.bg
                font.family: "monospace"
                font.pixelSize: 14
                selectByMouse: true

                onTextEdited: launcher.refresh()
                Keys.onUpPressed: launcher.moveSelection(-1)
                Keys.onDownPressed: launcher.moveSelection(1)
                Keys.onTabPressed: launcher.moveSelection(1)
                Keys.onBacktabPressed: launcher.moveSelection(-1)
                Keys.onReturnPressed: launcher.launch(resultsList.currentIndex)
                Keys.onEnterPressed: launcher.launch(resultsList.currentIndex)

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !search.text
                    text: "Search applications…"
                    color: Colors.fgDark
                    font: search.font
                }
            }
        }

        ListView {
            id: resultsList

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: launcher.results
            boundsBehavior: Flickable.StopAtBounds

            onCurrentIndexChanged: {
                if (currentIndex >= 0)
                    positionViewAtIndex(currentIndex, ListView.Contain);
            }

            delegate: Rectangle {
                id: row

                required property int index
                required property var modelData

                width: resultsList.width
                height: 48
                radius: 8
                color: ListView.isCurrentItem ? Colors.blend(Colors.bg, Colors.magenta, 0.20)
                    : rowHover.hovered ? Colors.bgHighlight : "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 12

                    Image {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        source: "image://icon/" + encodeURIComponent(row.modelData.icon || "application-x-executable")
                        sourceSize: Qt.size(28, 28)
                        fillMode: Image.PreserveAspectFit
                    }

                    ColumnLayout {
                        spacing: 1

                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Colors.fg
                            font.family: "monospace"
                            font.pixelSize: 14
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: text !== ""
                            text: row.modelData.comment
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Colors.fgDark
                            font.family: "monospace"
                            font.pixelSize: 11
                        }
                    }
                }

                HoverHandler { id: rowHover }
                TapHandler { onTapped: launcher.launch(row.index) }
            }

            Text {
                anchors.centerIn: parent
                visible: launcher.results.length === 0
                text: "No applications found"
                color: Colors.fgDark
                font.family: "monospace"
            }
        }
    }
}
