import QtQuick
import QtQuick.Layouts
import Hypocrisy
import "Calculator.js" as Calculator

MenuWindow {
    id: launcher

    property var results: []

    boxWidth: Math.min(560, targetScreen.width - 20)
    boxHeight: Math.min(420, targetScreen.height - 20)
    title: "Hypocrisy Launcher"
    boxColor: Colors.bg
    borderColor: Colors.magenta

    function refresh() {
        const found = Applications.search(search.text);
        const value = Calculator.evaluate(search.text);
        if (value !== null) {
            const answer = Calculator.format(value, Qt.locale().decimalPoint);
            found.unshift({ name: "= " + answer, comment: "Press Enter to copy", glyph: "󰃬", answer: answer });
        }
        results = found;
        resultsList.currentIndex = 0;
        resultsList.positionViewAtBeginning();
    }

    function moveSelection(delta) {
        if (results.length)
            resultsList.currentIndex = (resultsList.currentIndex + delta + results.length) % results.length;
    }

    function launch(index) {
        const result = results[index];
        if (!result)
            return;
        // Before hiding: Wayland only lets the focused window copy.
        if (result.answer !== undefined)
            copy(result.answer);
        hide();
        if (result.id !== undefined)
            Applications.launch(result.id);
    }

    function copy(text) {
        clipboard.text = text;
        clipboard.selectAll();
        clipboard.copy();
    }

    // QML only reaches the clipboard through a text item.
    TextEdit { id: clipboard; visible: false; textFormat: TextEdit.PlainText }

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
                    text: "Search or calculate…"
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

                    Text {
                        Layout.preferredWidth: 28
                        visible: row.modelData.glyph !== undefined
                        horizontalAlignment: Text.AlignHCenter
                        text: row.modelData.glyph ?? ""
                        color: Colors.magenta
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 22
                    }

                    Image {
                        visible: row.modelData.glyph === undefined
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        source: row.modelData.glyph !== undefined ? ""
                            : "image://icon/" + encodeURIComponent(row.modelData.icon || "application-x-executable")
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
                text: "Nothing found"
                color: Colors.fgDark
                font.family: "monospace"
            }
        }
    }
}
