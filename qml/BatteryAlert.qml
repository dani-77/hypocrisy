import QtQml
import Hypocrisy

// Warns once at each of three levels of battery, 10, 5 and 3% by default, until
// it is plugged in. The idea is from Pond Interface.
QtObject {
    id: alert

    // The last level warned about, or 0.
    property int warned: 0
    readonly property int criticalLevel: Settings.values["battery/critical"]
    readonly property bool critical: warned > 0 && warned <= criticalLevel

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
        // The lowest that has been reached.
        const level = [criticalLevel, 5, Settings.values["battery/low"]].sort((a, b) => a - b)
            .find(limit => limit >= criticalLevel && Battery.level <= limit) ?? 0;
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
