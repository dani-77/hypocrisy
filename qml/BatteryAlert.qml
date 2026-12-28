import QtQml
import Hypocrisy

// Warns once at 10, 5 and 3% of battery, until it is plugged in. The idea is
// from Pond Interface.
QtObject {
    id: alert

    // The last level warned about, or 0.
    property int warned: 0
    readonly property bool critical: warned === 3

    signal raised
    signal cleared

    function check() {
        switch (Battery.present ? Battery.state : Battery.Unknown) {
        case Battery.Charging:
        case Battery.PendingCharge:
        case Battery.Full:
            if (warned) {
                warned = 0;
                cleared();
            }
            return;
        case Battery.Unknown:
            // Between two states, or UPower restarting.
            return;
        }
        const level = Battery.level <= 3 ? 3 : Battery.level <= 5 ? 5 : Battery.level <= 10 ? 10 : 0;
        if (level && (!warned || level < warned)) {
            warned = level;
            raised();
        }
    }

    Component.onCompleted: check()

    readonly property Connections watcher: Connections {
        target: Battery
        function onChanged() { alert.check(); }
    }
}
