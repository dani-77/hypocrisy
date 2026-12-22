// Artist and album picker, adapted from ATG and Utumno.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: picker

    property var results: []
    property int selected: 0

    readonly property string font: "JetBrainsMono Nerd Font"
    readonly property int fsize: 13

    boxWidth: Math.min(560, targetScreen.width - 20)
    boxHeight: Math.min(420, targetScreen.height - 20)
    title: "Hypocrisy Music"
    boxColor: Colors.bg
    borderColor: Colors.magenta

    function refresh() {
        // Stay on the same album when a scan changes the list.
        const path = results[selected]?.path;
        results = Albums.search(searchField.text);
        selected = Math.max(0, results.findIndex(album => album.path === path));
    }

    function moveSelection(delta) {
        if (results.length)
            selected = (selected + delta + results.length) % results.length;
    }

    function play(album) {
        if (!album)
            return;
        hide();
        Cmus.playAlbum(album.path);
    }

    onOpened: {
        searchField.clear();
        results = Albums.search("");
        selected = 0;
        list.positionViewAtBeginning();
        Albums.reload();
        searchField.forceActiveFocus();
    }

    Connections {
        target: Albums
        function onChanged() {
            if (picker.visible)
                picker.refresh();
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
            border.color: searchField.activeFocus ? Colors.magenta : Colors.muted

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Text {
                    text: "󰎈"
                    textFormat: Text.PlainText
                    font.family: picker.font
                    font.pixelSize: picker.fsize + 2
                    color: Colors.magenta
                }

                TextInput {
                    id: searchField

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    color: Colors.fg
                    selectionColor: Colors.magenta
                    selectedTextColor: Colors.bg
                    font.family: picker.font
                    font.pixelSize: picker.fsize + 1
                    selectByMouse: true

                    onTextEdited: {
                        picker.refresh();
                        picker.selected = 0;
                    }

                    Keys.onUpPressed: picker.moveSelection(-1)
                    Keys.onDownPressed: picker.moveSelection(1)
                    Keys.onTabPressed: picker.moveSelection(1)
                    Keys.onBacktabPressed: picker.moveSelection(-1)
                    Keys.onReturnPressed: picker.play(picker.results[picker.selected])
                    Keys.onEnterPressed: picker.play(picker.results[picker.selected])

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !searchField.text
                        text: "Search Artist / Album…"
                        color: Colors.fgDark
                        font: searchField.font
                    }
                }
            }
        }

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: picker.results
            currentIndex: picker.selected
            boundsBehavior: Flickable.StopAtBounds

            onCurrentIndexChanged: {
                if (currentIndex >= 0)
                    positionViewAtIndex(currentIndex, ListView.Contain);
            }

            delegate: Rectangle {
                id: row

                required property int index
                required property var modelData

                width: list.width
                height: 48
                radius: 8
                color: row.index === picker.selected
                    ? Colors.blend(Colors.bg, Colors.magenta, 0.22)
                    : rowHover.hovered ? Colors.bgHighlight : "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 12

                    Rectangle {
                        width: 3
                        height: 26
                        radius: 2
                        color: row.index === picker.selected ? Colors.magenta : "transparent"
                    }

                    Text {
                        text: "󰎈"
                        textFormat: Text.PlainText
                        font.family: picker.font
                        font.pixelSize: picker.fsize + 4
                        color: Colors.muted
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.family: picker.font
                            font.pixelSize: picker.fsize + 1
                            font.bold: row.index === picker.selected
                            color: Colors.fg
                        }

                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.artist
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.family: picker.font
                            font.pixelSize: picker.fsize - 2
                            color: Colors.fgDark
                        }
                    }
                }

                HoverHandler {
                    id: rowHover
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler { onTapped: picker.play(row.modelData) }
            }

            Text {
                anchors.centerIn: parent
                visible: picker.results.length === 0
                text: Albums.loading
                    ? "Loading albums…"
                    : "No albums found in cmus's library\nor in " + Albums.directory
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                font.family: picker.font
                font.pixelSize: picker.fsize
                color: Colors.fgDark
            }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            text: picker.results.length + " / " + Albums.count + " albums"
            textFormat: Text.PlainText
            font.family: picker.font
            font.pixelSize: picker.fsize - 2
            color: Colors.muted
        }
    }
}
