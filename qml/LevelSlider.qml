import QtQuick
import QtQuick.Controls.Basic
import Hypocrisy

Slider {
    id: slider

    property color accent: Colors.magenta

    background: Rectangle {
        x: slider.leftPadding
        y: slider.topPadding + (slider.availableHeight - height) / 2
        width: slider.availableWidth
        height: 5
        radius: 3
        color: Colors.muted

        Rectangle {
            width: parent.width * slider.visualPosition
            height: parent.height
            radius: parent.radius
            color: slider.accent
        }
    }
    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: slider.topPadding + (slider.availableHeight - height) / 2
        implicitWidth: 14
        implicitHeight: 14
        radius: 7
        color: slider.accent
        opacity: slider.enabled ? 1 : 0.55
    }
}
