import QtQuick
import QtQuick.Layouts
import Hypocrisy
import "Calculator.js" as Calculator

MenuWindow {
    id: launcher

    property var results: []

    // Nothing here ends the session at once: Enter is too easy to press.
    readonly property var actions: [
        { name: "Lock screen", comment: "Lock the session", glyph: "󰌾", words: "", session: "lock" },
        { name: "Suspend", comment: "Suspend the computer", glyph: "󰒲", words: "sleep", session: "suspend" },
        { name: "Session menu", comment: "Restart, shut down or log out", glyph: "󰐥",
          words: "restart reboot shut down shutdown poweroff log out logout exit", menu: "session" },
        { name: "Dashboard", comment: "System, weather, music and network", glyph: "󰕮", words: "weather network", menu: "dashboard" },
        { name: "Calendar", comment: "The month", glyph: "󰃭", words: "date month", menu: "calendar" },
        { name: "Music", comment: "Choose an album", glyph: "󰎈", words: "album cmus", menu: "music" },
        ...(Mixer.supported ? [{ name: "Sound", comment: "Devices and the volume of each program", glyph: "󰕾",
          words: "volume audio output input microphone speakers headphones", menu: "sound" }] : []),
        { name: "Notifications", comment: "Those not dismissed", glyph: "󰂚", words: "messages do not disturb", menu: "notifications" },
        { name: "Settings", comment: "Bar, notifications, appearance and system", glyph: "󰒓", words: "preferences options configuration", menu: "settings" },
        { name: "System monitor", comment: "Processes using the CPU and memory", glyph: "󰍛",
          words: "cpu memory ram processes", menu: "monitor" },
        { name: "Wallpaper", comment: "Choose the wallpaper and the colors", glyph: "󰸉",
          words: "background theme colors", menu: "wallpaper" }
    ]

    signal menuRequested(string name, var screen)

    boxWidth: Math.min(560, targetScreen.width - 20)
    boxHeight: Math.min(420, targetScreen.height - 20)
    title: "Hypocrisy Launcher"
    boxColor: Colors.bg
    borderColor: Colors.magenta

    function refresh() {
        const found = withActions(Applications.search(search.text));
        const value = Calculator.evaluate(search.text);
        if (value !== null) {
            const answer = Calculator.format(value, Qt.locale().decimalPoint);
            found.unshift({ name: "= " + answer, comment: "Press Enter to copy", glyph: "󰃬", answer: answer });
        }
        results = found;
        resultsList.currentIndex = 0;
        resultsList.positionViewAtBeginning();
    }

    // Only the start of a word finds an action, ranked as in Applications.
    function actionRank(action, query) {
        const name = action.name.toLowerCase();
        if (name.startsWith(query))
            return 0;
        if (name.includes(" " + query))
            return 1;
        return (" " + action.words).includes(" " + query) ? 3 : -1;
    }

    // Programs go before the actions that match as well.
    function withActions(programs) {
        const query = search.text.trim().toLowerCase();
        if (!query)
            return programs;
        const list = [];
        for (let rank = 0; rank <= 3; ++rank)
            list.push(...programs.filter(program => program.rank === rank),
                      ...actions.filter(action => actionRank(action, query) === rank));
        return list;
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
        // Let the popup give up the keyboard and pointer first.
        else if (result.session !== undefined)
            Qt.callLater(() => Session.run(result.session));
        else if (result.menu !== undefined)
            Qt.callLater(() => menuRequested(result.menu, targetScreen));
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
                                + "?" + Settings.values["appearance/iconTheme"]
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
