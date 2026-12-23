import QtQuick
import Hypocrisy

// The wallpaper of a monitor on Wayland. On X11 it is on the root window.
Window {
    id: background

    // Qt chooses the monitor by the position, on Wayland too.
    x: screen.virtualX
    y: screen.virtualY
    width: screen.width
    height: screen.height
    title: "Hypocrisy Wallpaper"
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
    visible: false
    color: "#1a1b26"

    Component.onCompleted: {
        LayerShell.background(background);
        visible = true;
    }

    Image {
        anchors.fill: parent
        asynchronous: true
        // Until the next one is ready.
        retainWhileLoading: true
        cache: false
        sourceSize: Qt.size(Math.round(background.width * Screen.devicePixelRatio),
                            Math.round(background.height * Screen.devicePixelRatio))
        // The width and not the scale, which changes without a signal.
        source: Wallpaper.ready ? "image://wallpaper/" + background.width + "/"
                                  + encodeURIComponent(Wallpaper.currentPath) : ""
    }
}
