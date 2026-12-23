// The processes using the most CPU or memory, after ATG and Utumno's monitor.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: monitor

    readonly property string font: "JetBrainsMono Nerd Font"
    readonly property color cardColor: Colors.blend(Colors.bg, Qt.color("white"), 0.04)
    readonly property color mutedLabel: Colors.blend(Colors.muted, Colors.fgDark, 0.48)

    boxWidth: Math.min(680, targetScreen.width - 20)
    boxHeight: content.implicitHeight + 40
    title: "Hypocrisy System Monitor"
    boxColor: Colors.bg
    borderColor: Colors.muted
    borderWidth: 1

    // Opens on a tab, changes to it, or closes when it is already there.
    function toggleTab(tab, output) {
        const memory = tab === "memory";
        if (visible && Processes.byMemory === memory) {
            hide();
            return;
        }
        Processes.byMemory = memory;
        openOn(output);
    }

    onVisibleChanged: Processes.running = visible

    component Label: Text {
        textFormat: Text.PlainText
        color: Colors.fg
        font.family: monitor.font
        font.pixelSize: 13
    }

    component StatCard: Rectangle {
        id: card

        required property string label
        required property string value
        required property string detail
        required property color accent

        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 84
        radius: 8
        color: monitor.cardColor

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 2

            Label { text: card.label; color: monitor.mutedLabel; font.pixelSize: 11 }
            Label { text: card.value; color: card.accent; font.pixelSize: 22; font.bold: true }
            Label { text: card.detail; color: monitor.mutedLabel; font.pixelSize: 11 }
        }
    }

    component Tab: Rectangle {
        id: tab

        required property string label
        required property bool memory
        readonly property bool active: Processes.byMemory === memory

        implicitWidth: tabLabel.implicitWidth + 24
        implicitHeight: 28
        radius: 6
        color: active ? Colors.blue : tabHover.hovered ? Colors.muted : Colors.bgHighlight

        Accessible.role: Accessible.PageTab
        Accessible.name: label
        Accessible.onPressAction: Processes.byMemory = memory

        Label {
            id: tabLabel

            anchors.centerIn: parent
            text: tab.label
            color: tab.active ? Colors.bg : Colors.fgDark
        }

        HoverHandler { id: tabHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: Processes.byMemory = tab.memory }
    }

    component Row4: RowLayout {
        id: row

        required property string name
        required property string pid
        required property string cpu
        required property string memory
        property color textColor: Colors.fg

        spacing: 8

        Label { Layout.fillWidth: true; text: row.name; color: row.textColor; elide: Text.ElideRight }
        Label { Layout.preferredWidth: 70; text: row.pid; color: monitor.mutedLabel; horizontalAlignment: Text.AlignRight }
        Label { Layout.preferredWidth: 70; text: row.cpu; color: row.textColor; horizontalAlignment: Text.AlignRight }
        Label { Layout.preferredWidth: 70; text: row.memory; color: row.textColor; horizontalAlignment: Text.AlignRight }
    }

    ColumnLayout {
        id: content

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 20
        spacing: 12

        Keys.onTabPressed: Processes.byMemory = !Processes.byMemory
        Keys.onLeftPressed: Processes.byMemory = false
        Keys.onRightPressed: Processes.byMemory = true

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StatCard {
                label: "CPU"
                value: SystemStats.cpu >= 0 ? SystemStats.cpu + "%" : "N/A"
                detail: SystemStats.cores + " logical cores"
                accent: Colors.green
            }

            StatCard {
                label: "Memory"
                value: SystemStats.memory >= 0 ? SystemStats.memory + "%" : "N/A"
                detail: SystemStats.memoryUsed.toFixed(1) + " / " + SystemStats.memoryTotal.toFixed(1) + " GiB"
                accent: Colors.cyanAccent
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Tab { label: "CPU"; memory: false }
            Tab { label: "Memory"; memory: true }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: "Sorted by " + (Processes.byMemory ? "memory" : "CPU")
                color: monitor.mutedLabel
                font.pixelSize: 11
            }
        }

        Row4 {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            name: "PROCESS"
            pid: "PID"
            cpu: "CPU"
            memory: "RAM"
            textColor: monitor.mutedLabel
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Repeater {
                // A fixed number, so that the window keeps its size.
                model: 12

                Rectangle {
                    id: line

                    required property int index
                    readonly property var process: Processes.top[index]

                    Layout.fillWidth: true
                    implicitHeight: 26
                    radius: 6
                    color: monitor.cardColor

                    Row4 {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        visible: line.process !== undefined
                        name: line.process?.name ?? ""
                        pid: line.process?.pid ?? ""
                        cpu: (line.process?.cpu ?? 0).toFixed(1) + "%"
                        memory: (line.process?.memory ?? 0).toFixed(1) + "%"
                    }
                }
            }
        }
    }

    onOpened: content.forceActiveFocus()
}
