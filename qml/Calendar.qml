// A month at a time, under the clock.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: calendar

    readonly property string font: "JetBrainsMono Nerd Font"
    readonly property color accent: Colors.blue
    // The middle of the clock, from the left of the screen, or -1 for the middle
    // of the screen.
    property real center: -1
    property date today: new Date()
    // At noon, so that clock changes never move a day.
    property date month: firstOf(today, 0)
    readonly property int firstDay: {
        switch (Settings.values["calendar/firstDay"]) {
        case "monday": return 1;
        case "sunday": return 0;
        default: return Qt.locale().firstDayOfWeek % 7;
        }
    }
    // Always six weeks, so that the height does not change.
    readonly property var days: {
        const offset = (month.getDay() - firstDay + 7) % 7;
        return Array.from({ length: 42 }, (_, i) =>
            new Date(month.getFullYear(), month.getMonth(), 1 - offset + i, 12));
    }

    boxX: Math.round(Math.max(10, Math.min((center < 0 ? targetScreen.width / 2 : center) - boxWidth / 2,
                                           targetScreen.width - boxWidth - 10)))
    boxY: 56
    boxWidth: 308
    boxHeight: content.implicitHeight + 28
    title: "Hypocrisy Calendar"
    boxColor: Colors.bg
    borderColor: Colors.muted
    borderWidth: 1

    function toggleAt(position, output) {
        center = position;
        toggleOn(output);
    }

    function firstOf(date, months) {
        return new Date(date.getFullYear(), date.getMonth() + months, 1, 12);
    }

    function shift(months) {
        month = firstOf(month, months);
    }

    function showToday() {
        month = firstOf(today, 0);
    }

    function capitalized(text) {
        return text.charAt(0).toUpperCase() + text.slice(1);
    }

    onOpened: {
        today = new Date();
        showToday();
        content.forceActiveFocus();
    }
    onVisibleChanged: if (!visible) center = -1

    // Open past midnight.
    Timer {
        interval: 1000
        repeat: true
        running: calendar.visible
        onTriggered: {
            const now = new Date();
            if (now.toDateString() !== calendar.today.toDateString())
                calendar.today = now;
        }
    }

    component Label: Text {
        textFormat: Text.PlainText
        color: Colors.fg
        font.family: calendar.font
        font.pixelSize: 13
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    component ArrowButton: Rectangle {
        id: button

        required property string icon
        required property string label
        signal clicked

        implicitWidth: 30
        implicitHeight: 30
        radius: 7
        color: buttonHover.hovered ? Colors.bgHighlight : "transparent"

        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: clicked()

        Label {
            anchors.centerIn: parent
            text: button.icon
            font.pixelSize: 18
        }

        HoverHandler { id: buttonHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: button.clicked() }
    }

    // A notch of the wheel is a month.
    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        property real turned: 0
        onActiveChanged: turned = 0
        onWheel: event => {
            turned += event.angleDelta.y;
            const notches = Math.trunc(turned / 120);
            if (notches) {
                turned -= notches * 120;
                calendar.shift(-notches);
            }
        }
    }

    ColumnLayout {
        id: content

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 8

        Keys.onLeftPressed: calendar.shift(-1)
        Keys.onRightPressed: calendar.shift(1)
        Keys.onUpPressed: calendar.shift(-12)
        Keys.onDownPressed: calendar.shift(12)
        Keys.onPressed: event => {
            switch (event.key) {
            case Qt.Key_PageUp: calendar.shift(-1); break;
            case Qt.Key_PageDown: calendar.shift(1); break;
            case Qt.Key_Home: calendar.showToday(); break;
            default: return;
            }
            event.accepted = true;
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            ArrowButton {
                icon: "󰅁"
                label: "Previous month"
                onClicked: calendar.shift(-1)
            }

            Label {
                Layout.fillWidth: true
                text: calendar.capitalized(Qt.locale().standaloneMonthName(calendar.month.getMonth()))
                    + " " + calendar.month.getFullYear()
                color: titleHover.hovered ? calendar.accent : Colors.fg
                font.pixelSize: 15
                font.bold: true

                Accessible.role: Accessible.Button
                Accessible.name: text + ", go to today"
                Accessible.onPressAction: calendar.showToday()

                HoverHandler { id: titleHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: calendar.showToday() }
            }

            ArrowButton {
                icon: "󰅂"
                label: "Next month"
                onClicked: calendar.shift(1)
            }
        }

        Grid {
            Layout.alignment: Qt.AlignHCenter
            columns: 7

            Repeater {
                model: 7

                Label {
                    required property int index

                    width: 40
                    height: 26
                    text: Qt.locale().standaloneDayName((calendar.firstDay + index) % 7, Locale.ShortFormat)
                        .replace(".", "").slice(0, 3)
                    color: Colors.fgDark
                    font.pixelSize: 11
                }
            }

            Repeater {
                model: calendar.days

                Item {
                    id: cell

                    required property date modelData
                    readonly property bool isToday: modelData.toDateString() === calendar.today.toDateString()

                    width: 40
                    height: 32

                    Rectangle {
                        anchors.centerIn: parent
                        width: 30
                        height: 28
                        radius: 7
                        visible: cell.isToday
                        color: calendar.accent
                    }

                    Label {
                        anchors.fill: parent
                        text: cell.modelData.getDate()
                        color: cell.isToday ? Colors.bg : Colors.fg
                        opacity: cell.isToday || cell.modelData.getMonth() === calendar.month.getMonth() ? 1 : 0.35
                        font.bold: cell.isToday
                    }
                }
            }
        }
    }
}
