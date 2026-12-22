// Menu of a tray icon, adapted from ATG. Submenus replace the list, with an
// entry to go back.
import QtQuick
import Hypocrisy

MenuWindow {
    id: menu

    property real center: 0
    property int selected: -1

    x: Math.max(targetScreen.virtualX + 10, Math.min(targetScreen.virtualX + center - width / 2,
        targetScreen.virtualX + targetScreen.width - width - 10))
    y: targetScreen.virtualY + 56
    width: 260
    height: Math.min(Math.max(entries.implicitHeight, 30) + 16, targetScreen.height - 72)
    title: "Hypocrisy Tray Menu"
    borderColor: Colors.magenta
    borderWidth: 1

    // position is the middle of the icon, from the left of the screen.
    function openFor(item, output, position) {
        if (!item.menuPath)
            return;
        center = position;
        content.open(item.service, item.menuPath);
        openOn(output);
    }

    function choose(entry) {
        if (!entry || !entry.enabled || entry.separator)
            return;
        if (entry.submenu) {
            content.enter(entry.id);
        } else {
            content.trigger(entry.id);
            hide();
        }
    }

    function moveSelection(delta) {
        const list = content.entries;
        for (let i = 1; i <= list.length; ++i) {
            const start = selected < 0 && delta < 0 ? 0 : selected;
            const next = ((start + i * delta) % list.length + list.length) % list.length;
            if (list[next].enabled && !list[next].separator) {
                selected = next;
                return;
            }
        }
    }

    onOpened: list.forceActiveFocus()
    onVisibleChanged: if (!visible) content.close()

    DBusMenu {
        id: content
        // Empty between levels.
        onEntriesChanged: if (menu.selected >= content.entries.length) menu.selected = -1
        onGone: menu.hide()
    }

    component Entry: Rectangle {
        id: entry

        property string label: ""
        property string mark: ""
        property bool active: true
        property bool current: false
        signal chosen

        width: entries.width
        height: 30
        radius: 6
        color: active && (current || entryHover.hovered) ? Colors.bgHighlight : "transparent"
        opacity: active ? 1 : 0.45

        Accessible.role: Accessible.MenuItem
        Accessible.name: label
        Accessible.onPressAction: if (active) chosen()

        Text {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 28
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            text: entry.label
            textFormat: Text.PlainText
            color: Colors.fg
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 13
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: entry.mark
            color: Colors.magenta
            font.pixelSize: 13
        }

        HoverHandler { id: entryHover }
        TapHandler { enabled: entry.active; onTapped: entry.chosen() }
    }

    Flickable {
        id: list

        anchors.fill: parent
        anchors.margins: 8
        clip: true
        contentHeight: entries.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        Keys.onUpPressed: menu.moveSelection(-1)
        Keys.onDownPressed: menu.moveSelection(1)
        Keys.onLeftPressed: content.back()
        Keys.onRightPressed: {
            const entry = content.entries[menu.selected];
            if (entry?.submenu)
                menu.choose(entry);
        }
        Keys.onReturnPressed: menu.choose(content.entries[menu.selected])
        Keys.onEnterPressed: menu.choose(content.entries[menu.selected])

        Column {
            id: entries
            width: parent.width

            Entry {
                visible: content.inSubmenu
                label: "‹ Back"
                onChosen: content.back()
            }

            Repeater {
                model: content.entries

                Item {
                    id: row

                    required property int index
                    required property var modelData

                    width: entries.width
                    height: modelData.separator ? 9 : 30

                    Rectangle {
                        anchors.centerIn: parent
                        visible: row.modelData.separator
                        width: parent.width - 12
                        height: 1
                        color: Colors.bgHighlight
                    }

                    Entry {
                        visible: !row.modelData.separator
                        label: row.modelData.text
                        active: row.modelData.enabled
                        current: menu.selected === row.index
                        mark: row.modelData.submenu ? "›" : row.modelData.checked ? "✓" : ""
                        onChosen: menu.choose(row.modelData)
                    }
                }
            }
        }
    }
}
