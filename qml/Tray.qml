// StatusNotifier icons, adapted from ATG. Left click activates, middle click
// runs the secondary action, right click opens the menu and the wheel is
// passed on.
import QtQuick
import Hypocrisy

Row {
    id: tray

    // The icon under the pointer, for the tooltip.
    property Item hoveredIcon: null

    signal menuRequested(var item, real center)

    spacing: 8
    visible: icons.count > 0

    Repeater {
        id: icons
        model: SystemTray.items

        Rectangle {
            id: icon

            required property var modelData
            readonly property string title: modelData?.title ?? ""

            function openMenu() {
                if (modelData.menuPath) {
                    tray.menuRequested(modelData, icon.mapToItem(null, width / 2, 0).x);
                } else {
                    const at = where();
                    modelData.contextMenu(at.x, at.y);
                }
            }

            function where() {
                return icon.mapToGlobal(width / 2, height);
            }

            anchors.verticalCenter: parent.verticalCenter
            width: 24
            height: 24
            radius: 6
            color: hover.hovered ? Colors.bgHighlight : "transparent"

            Accessible.role: Accessible.Button
            Accessible.name: title
            Accessible.onPressAction: click()

            function click() {
                const at = where();
                if (modelData.onlyMenu)
                    openMenu();
                else
                    modelData.activate(at.x, at.y);
            }

            Component.onDestruction: if (tray.hoveredIcon === icon) tray.hoveredIcon = null

            Image {
                anchors.centerIn: parent
                width: 18
                height: 18
                sourceSize: Qt.size(36, 36)
                fillMode: Image.PreserveAspectFit
                source: icon.modelData?.icon ?? ""
            }

            Connections {
                target: icon.modelData
                function onMenuWanted() { icon.openMenu(); }
            }

            HoverHandler {
                id: hover
                cursorShape: Qt.PointingHandCursor
                onHoveredChanged: {
                    if (hovered)
                        tray.hoveredIcon = icon;
                    else if (tray.hoveredIcon === icon)
                        tray.hoveredIcon = null;
                }
            }
            TapHandler { onTapped: icon.click() }
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                onTapped: {
                    const at = icon.where();
                    icon.modelData.secondaryActivate(at.x, at.y);
                }
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: icon.openMenu()
            }
            WheelHandler {
                orientation: Qt.Vertical
                onWheel: event => icon.modelData.scroll(event.angleDelta.y, false)
            }
        }
    }
}
