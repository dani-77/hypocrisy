import QtQml
import Hypocrisy

// Sends play, next and previous to what is playing, or to what played last: cmus
// or a player with MPRIS.
QtObject {
    id: keys

    property bool lastWasMpris: false
    // Waiting for what cmus is doing.
    property string pending: ""

    function press(action) {
        if (Mpris.playing) {
            send(Mpris, action);
            return;
        }
        pending = action;
        Cmus.refresh();
    }

    function send(player, action) {
        lastWasMpris = player === Mpris;
        switch (action) {
        case "play-pause": player.togglePlay(); break;
        case "next": player.next(); break;
        case "previous": player.previous(); break;
        }
    }

    readonly property Connections cmus: Connections {
        target: Cmus
        function onRefreshed() {
            const action = keys.pending;
            keys.pending = "";
            if (action)
                keys.send(Mpris.available && !Cmus.playing && (keys.lastWasMpris || !Cmus.running) ? Mpris : Cmus, action);
        }
    }

    readonly property Connections mpris: Connections {
        target: Mpris
        function onChanged() {
            if (Mpris.playing)
                keys.lastWasMpris = true;
        }
    }
}
