// What can be changed in the shell. Everything applies at once.
import QtQuick
import QtQuick.Layouts
import Hypocrisy

MenuWindow {
    id: panel

    property int page: 0
    readonly property string font: "JetBrainsMono Nerd Font"
    readonly property var pages: [
        { name: "Appearance", glyph: "󰏘", content: appearancePage },
        { name: "Bar", glyph: "󰍜", content: barPage },
        { name: "Notifications", glyph: "󰂚", content: notificationsPage },
        { name: "System", glyph: "󰒓", content: systemPage }
    ]
    // Only the icons of the pages fit.
    readonly property bool narrow: boxWidth < 620

    signal wallpaperRequested(var screen)

    boxWidth: Math.min(760, targetScreen.width - 20)
    boxHeight: Math.min(500, targetScreen.height - 20)
    title: "Hypocrisy Settings"
    boxColor: Colors.bg
    borderColor: Colors.magenta

    Shortcut { sequences: ["Ctrl+Tab", "Ctrl+PgDown"]; onActivated: panel.page = (panel.page + 1) % 4 }
    Shortcut { sequences: ["Ctrl+Shift+Tab", "Ctrl+PgUp"]; onActivated: panel.page = (panel.page + 3) % 4 }

    // Here and not in the page, which is gone once the panel hides.
    function chooseWallpaper() {
        const output = targetScreen;
        hide();
        Qt.callLater(() => panel.wallpaperRequested(output));
    }

    // Built when it opens, so that a closed panel costs next to nothing.
    Loader {
        anchors.fill: parent
        anchors.margins: 12
        active: panel.visible
        sourceComponent: RowLayout {
            spacing: 12

            ColumnLayout {
                Layout.fillHeight: true
                Layout.fillWidth: false
                Layout.preferredWidth: panel.narrow ? 44 : 170
                spacing: 4

                Repeater {
                    model: panel.pages

                    Rectangle {
                        id: tab

                        required property var modelData
                        required property int index
                        readonly property bool current: panel.page === index

                        Layout.fillWidth: true
                        implicitHeight: 38
                        radius: 8
                        color: current ? Colors.bgHighlight : tabHover.hovered ? Colors.bgDark : "transparent"
                        border.width: activeFocus ? 1 : 0
                        border.color: Colors.magenta
                        activeFocusOnTab: true

                        Accessible.role: Accessible.PageTab
                        Accessible.name: modelData.name
                        Accessible.onPressAction: panel.page = index
                        Keys.onSpacePressed: panel.page = index
                        Keys.onReturnPressed: panel.page = index

                        Row {
                            anchors.left: parent.left
                            anchors.leftMargin: 13
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 10

                            Text {
                                text: tab.modelData.glyph
                                color: tab.current ? Colors.magenta : Colors.fgDark
                                font.family: panel.font
                                font.pixelSize: 15
                            }
                            Text {
                                visible: !panel.narrow
                                text: tab.modelData.name
                                color: tab.current ? Colors.fg : Colors.fgDark
                                font.family: panel.font
                                font.pixelSize: 13
                            }
                        }

                        HoverHandler { id: tabHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: panel.page = tab.index }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            Rectangle {
                Layout.fillHeight: true
                implicitWidth: 1
                color: Colors.muted
            }

            ColumnLayout {
                spacing: 8

                Text {
                    Layout.leftMargin: 10
                    text: panel.pages[panel.page].name
                    color: Colors.fg
                    font.family: panel.font
                    font.pixelSize: 16
                    font.bold: true
                }

                Flickable {
                    id: scroll

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentHeight: content.height
                    interactive: contentHeight > height
                    boundsBehavior: Flickable.StopAtBounds

                    Loader {
                        id: content

                        width: scroll.width
                        sourceComponent: panel.pages[panel.page].content
                        onLoaded: scroll.contentY = 0
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    visible: text !== ""
                    text: Settings.error
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: Colors.red
                    font.family: panel.font
                    font.pixelSize: 12
                }
            }
        }
    }

    Component {
        id: appearancePage

        Column {
            SettingRow {
                width: parent.width
                label: "Wallpaper"
                note: Wallpaper.currentPath.split("/").pop() || "The backdrop of Hypocrisy"
                control: Rectangle {
                    implicitWidth: chooseText.implicitWidth + 20
                    implicitHeight: 28
                    radius: 7
                    color: chooseHover.hovered || activeFocus ? Colors.muted : Colors.bgHighlight
                    activeFocusOnTab: true

                    Accessible.role: Accessible.Button
                    Accessible.name: "Choose the wallpaper"
                    Accessible.onPressAction: panel.chooseWallpaper()
                    Keys.onSpacePressed: panel.chooseWallpaper()
                    Keys.onReturnPressed: panel.chooseWallpaper()

                    Text {
                        id: chooseText

                        anchors.centerIn: parent
                        text: "Choose…"
                        color: Colors.fg
                        font.family: panel.font
                        font.pixelSize: 12
                    }
                    HoverHandler { id: chooseHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: panel.chooseWallpaper() }
                }
            }
            SettingRow {
                width: parent.width
                label: "Theme mix"
                note: "Colors from the wallpaper"
                control: RowLayout {
                    spacing: 8

                    LevelSlider {
                        implicitWidth: 180
                        value: Theme.mix
                        Accessible.name: "Theme mix"
                        onMoved: Theme.mix = value
                    }
                    Text {
                        Layout.preferredWidth: 40
                        horizontalAlignment: Text.AlignRight
                        text: Math.round(Theme.mix * 100) + "%"
                        color: Colors.fg
                        font.family: panel.font
                        font.pixelSize: 12
                    }
                }
            }
            SettingRow {
                width: parent.width
                key: "appearance/corners"
                label: "Corners"
                note: "Automatic: round with a compositor"
                kind: "choice"
                options: [{ value: "auto", text: "Automatic" }, { value: "round", text: "Round" },
                    { value: "square", text: "Square" }]
            }
            SettingRow {
                width: parent.width
                key: "appearance/iconTheme"
                label: "Icon theme"
                kind: "choice"
                options: [{ value: "", text: "Same as GTK" }].concat(
                    Settings.iconThemes.map(name => ({ value: name, text: name })))
            }
        }
    }

    Component {
        id: barPage

        Column {
            Repeater {
                model: [
                    { key: "bar/weather", label: "Weather" },
                    { key: "bar/cpu", label: "Processor" },
                    { key: "bar/memory", label: "Memory" },
                    { key: "bar/volume", label: "Volume" },
                    { key: "bar/network", label: "Network" },
                    { key: "bar/battery", label: "Battery" }
                ]

                SettingRow {
                    required property var modelData

                    width: parent.width
                    key: modelData.key
                    label: modelData.label
                }
            }
            SettingRow {
                width: parent.width
                key: "bar/clock"
                label: "Clock"
                kind: "choice"
                options: [{ value: "auto", text: "Automatic" }, { value: "24", text: "24 h" },
                    { value: "12", text: "12 h" }]
            }
            SettingRow {
                width: parent.width
                key: "calendar/firstDay"
                label: "Week starts on"
                kind: "choice"
                options: [{ value: "auto", text: "Automatic" }, { value: "monday", text: "Monday" },
                    { value: "sunday", text: "Sunday" }]
            }
        }
    }

    Component {
        id: notificationsPage

        Column {
            SettingRow {
                width: parent.width
                key: "notifications/enabled"
                label: "Show notifications"
                note: Settings.values["notifications/enabled"] && !Notifications.active
                    ? "Another program shows them now" : "Turn it off to leave them to another program"
            }
            SettingRow {
                width: parent.width
                label: "Do not disturb"
                note: "Only the urgent ones appear"
                control: SettingSwitch {
                    checked: Notifications.doNotDisturb
                    Accessible.name: "Do not disturb"
                    onToggled: Notifications.doNotDisturb = checked
                }
            }
            SettingRow {
                width: parent.width
                key: "notifications/seconds"
                label: "Time on the screen"
                note: "Unless the program asks for another"
                kind: "number"
                from: 2
                to: 30
                unit: " s"
            }
            SettingRow {
                width: parent.width
                key: "notifications/banners"
                label: "At the same time"
                kind: "number"
                from: 1
                to: 8
            }
            SettingRow {
                width: parent.width
                key: "notifications/corner"
                label: "Corner"
                kind: "choice"
                options: [{ value: "top-left", text: "󰧄" }, { value: "top-right", text: "󰧆" },
                    { value: "bottom-left", text: "󰦸" }, { value: "bottom-right", text: "󰦺" }]
            }
        }
    }

    Component {
        id: systemPage

        Column {
            SettingRow {
                width: parent.width
                key: "weather/location"
                label: "Weather for"
                note: "A city, such as Porto"
                kind: "text"
                placeholder: "Where the connection is"
            }
            SettingRow {
                width: parent.width
                key: "programs/terminal"
                label: "Terminal"
                kind: "program"
                placeholder: "The first one found"
            }
            SettingRow {
                width: parent.width
                key: "folders/music"
                label: "Music folder"
                kind: "folder"
                placeholder: Albums.directory
            }
            SettingRow {
                width: parent.width
                key: "folders/wallpapers"
                label: "Wallpaper folder"
                kind: "folder"
                placeholder: Wallpaper.directory
            }
            SettingRow {
                width: parent.width
                visible: Battery.present
                key: "battery/low"
                label: "Low battery warning"
                kind: "number"
                from: 5
                to: 50
                unit: "%"
            }
            SettingRow {
                width: parent.width
                visible: Battery.present
                key: "battery/critical"
                label: "Critical battery warning"
                note: "This one stays on the screen"
                kind: "number"
                from: 1
                to: 20
                unit: "%"
            }
        }
    }
}
