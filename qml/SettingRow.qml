// A setting: its name, a note, a button to put it back, and its control.
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Hypocrisy

Item {
    id: row

    // In Settings, or empty for something else with its own control.
    property string key: ""
    required property string label
    property string note: ""
    // "switch", "number", "choice", "text", "folder" or "program".
    property string kind: "switch"
    // Of a number.
    property int from: 0
    property int to: 100
    property string unit: ""
    // Of a choice: { value, text }.
    property var options: []
    // Shown in an empty text.
    property string placeholder: ""
    property Component control: kind === "switch" ? switchControl : kind === "number" ? numberControl
        : kind === "choice" ? choiceControl : textControl

    readonly property var value: key ? Settings.values[key] : undefined
    readonly property string variable: key ? Settings.locked[key] ?? "" : ""
    readonly property string problem: typeof value === "string" ? Settings.problem(kind, value) : ""
    readonly property bool wide: kind === "choice" && options.length > 4

    implicitHeight: layout.implicitHeight + 18

    function change(to) {
        Settings.set(key, to);
    }

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: rowHover.hovered ? Colors.bgHighlight : "transparent"
        opacity: 0.45
    }

    HoverHandler { id: rowHover }

    GridLayout {
        id: layout

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.margins: 10
        columns: row.wide ? 2 : 3
        columnSpacing: 10
        rowSpacing: 8

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                Layout.fillWidth: true
                text: row.label
                color: Colors.fg
                elide: Text.ElideRight
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 13
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: row.variable ? "Set by " + row.variable : row.problem || row.note
                textFormat: Text.PlainText
                color: row.variable ? Colors.yellow : row.problem ? Colors.red : Colors.fgDark
                wrapMode: Text.Wrap
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 11
            }
        }

        // Keeps its place, so that the control does not move.
        Text {
            id: undo

            readonly property bool shown: row.variable === "" && Settings.modified.includes(row.key)

            opacity: shown ? 1 : 0
            text: "󰕌"
            color: undoHover.hovered || activeFocus ? Colors.magenta : Colors.fgDark
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 15
            activeFocusOnTab: shown

            Accessible.role: Accessible.Button
            Accessible.name: "Reset " + row.label
            Accessible.ignored: !shown
            Accessible.onPressAction: Settings.reset(row.key)
            Keys.onSpacePressed: Settings.reset(row.key)
            Keys.onReturnPressed: Settings.reset(row.key)

            HoverHandler { id: undoHover; margin: 7; enabled: undo.shown; cursorShape: Qt.PointingHandCursor }
            TapHandler { margin: 7; enabled: undo.shown; onTapped: Settings.reset(row.key) }
        }

        Loader {
            Layout.columnSpan: row.wide ? 2 : 1
            Layout.fillWidth: row.wide
            Layout.alignment: Qt.AlignRight
            enabled: row.variable === ""
            opacity: enabled ? 1 : 0.5
            sourceComponent: row.control
        }
    }

    Component {
        id: switchControl

        SettingSwitch {
            checked: row.value === true
            Accessible.name: row.label
            onToggled: row.change(checked)
        }
    }

    Component {
        id: numberControl

        RowLayout {
            spacing: 8

            LevelSlider {
                implicitWidth: 180
                from: row.from
                to: row.to
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: row.value
                Accessible.name: row.label
                onMoved: row.change(value)
            }
            Text {
                Layout.preferredWidth: 40
                horizontalAlignment: Text.AlignRight
                text: row.value + row.unit
                color: Colors.fg
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 12
            }
        }
    }

    Component {
        id: choiceControl

        Flow {
            spacing: 6

            Repeater {
                model: row.options

                Rectangle {
                    id: option

                    required property var modelData
                    readonly property bool chosen: row.value === modelData.value

                    implicitWidth: optionText.implicitWidth + 20
                    implicitHeight: 28
                    radius: 7
                    color: chosen ? Colors.magenta : optionHover.hovered ? Colors.muted : Colors.bgHighlight
                    border.width: activeFocus ? 1 : 0
                    border.color: Colors.fg
                    activeFocusOnTab: true

                    Accessible.role: Accessible.RadioButton
                    Accessible.name: row.label + ": " + modelData.text
                    Accessible.checked: chosen
                    Accessible.onPressAction: row.change(modelData.value)
                    Keys.onSpacePressed: row.change(modelData.value)
                    Keys.onReturnPressed: row.change(modelData.value)

                    Text {
                        id: optionText

                        anchors.centerIn: parent
                        text: option.modelData.text
                        textFormat: Text.PlainText
                        color: option.chosen ? Colors.bg : Colors.fg
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 12
                    }

                    HoverHandler { id: optionHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: row.change(option.modelData.value) }
                }
            }
        }
    }

    Component {
        id: textControl

        // Saved with Enter or on leaving it. Escape leaves it as it was.
        TextField {
            id: field

            implicitWidth: 240
            implicitHeight: 30
            text: row.value
            placeholderText: row.placeholder
            placeholderTextColor: Colors.fgDark
            color: Colors.fg
            selectionColor: Colors.magenta
            selectedTextColor: Colors.bg
            selectByMouse: true
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 12
            Accessible.name: row.label
            background: Rectangle {
                radius: 7
                color: Colors.bgDark
                border.color: field.activeFocus ? Colors.magenta : Colors.muted
            }

            function save() {
                if (text.trim() !== row.value)
                    row.change(text);
            }

            onEditingFinished: save()
            Component.onDestruction: save()
            Keys.onEscapePressed: event => {
                text = row.value;
                event.accepted = false;
            }
        }
    }
}
