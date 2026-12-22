import QtQuick
import QtQml

Instantiator {
    id: shell

    property string clockText: ""

    function updateClock() {
        const now = new Date();
        clockText = now.toLocaleDateString(Qt.locale(), "ddd d MMM")
            + "  " + now.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
    }

    // A short interval keeps the clock right after suspend.
    readonly property Timer clock: Timer {
        interval: 1000
        repeat: true
        running: true
        triggeredOnStart: true
        onTriggered: shell.updateClock()
    }

    model: Application.screens

    delegate: Bar {
        required property var modelData

        screen: modelData
        clockText: shell.clockText
    }
}
