pragma Singleton
import QtQuick
import Hypocrisy

// Tokyo Night, mixed with the wallpaper's palette.
QtObject {
    readonly property bool paletteValid: Wallpaper.currentPath !== "" && Theme.palette.source === Wallpaper.currentPath
    readonly property real mix: paletteValid ? Theme.mix : 0

    // The transparent corners of a rounded window are black without a compositor.
    readonly property int windowRadius: {
        switch (Settings.values["appearance/corners"]) {
        case "round": return 12;
        case "square": return 0;
        default: return Compositor.running ? 12 : 0;
        }
    }

    readonly property color bg: pick("bg", "#1a1b26")
    readonly property color bgDark: pick("bgDark", "#16161e")
    readonly property color bgHighlight: pick("bgHighlight", "#292e42")
    readonly property color fg: pick("fg", "#c0caf5")
    readonly property color fgDark: pick("fgDark", "#a9b1d6")
    readonly property color muted: pick("muted", "#444b6a")
    readonly property color blue: pick("blue", "#7aa2f7")
    readonly property color cyanAccent: pick("cyanAccent", "#0db9d7")
    readonly property color magenta: pick("magenta", "#bb9af7")
    readonly property color red: pick("red", "#f7768e")
    readonly property color green: pick("green", "#9ece6a")
    readonly property color yellow: pick("yellow", "#e0af68")

    function blend(from, to, amount) {
        return Qt.rgba(from.r + (to.r - from.r) * amount,
                       from.g + (to.g - from.g) * amount,
                       from.b + (to.b - from.b) * amount,
                       from.a + (to.a - from.a) * amount);
    }

    function pick(key, base) {
        const value = Theme.palette[key];
        if (mix === 0 || typeof value !== "string" || !/^#[0-9a-f]{6}$/i.test(value))
            return base;
        return blend(Qt.color(base), Qt.color(value), mix);
    }
}
