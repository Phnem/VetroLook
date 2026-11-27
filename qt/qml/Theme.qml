pragma Singleton
import QtQuick

// Tokyo Glass tokens, copied from the 2.4.1 palette (src/theme.cpp) and sampled
// backgrounds of docs/assets. Change them here only.
QtObject {
    id: theme
    property bool light: false

    function ink(alpha: real): color {
        return light ? Qt.rgba(.075, .065, .055, alpha) : Qt.rgba(.99, .93, .81, alpha)
    }
    function shade(alpha: real): color {
        return light ? Qt.rgba(0, 0, 0, alpha) : Qt.rgba(1, 1, 1, alpha)
    }

    readonly property color window: light ? "#f5eacc" : "#12100c"
    readonly property color backdrop: light ? "#d8d2c2" : "#0b0a08"
    readonly property color text: ink(1)
    readonly property color dim: ink(.76)
    readonly property color faint: ink(light ? .60 : .58)
    readonly property color accent: light ? Qt.rgba(.84, .075, .055, 1) : Qt.rgba(1, .25, .18, 1)
    readonly property color selected: Qt.rgba(accent.r, accent.g, accent.b, .18)
    readonly property color glass: light ? Qt.rgba(.99, .95, .86, .36) : Qt.rgba(.16, .14, .115, .28)
    readonly property color glassEdge: light ? Qt.rgba(1, 1, 1, .8) : Qt.rgba(1, 1, 1, .13)
    readonly property color glassLift: light ? Qt.rgba(1, 1, 1, .34) : Qt.rgba(1, 1, 1, .055)
    // Used when the scene graph cannot blur: denser, never washed out.
    readonly property color glassFallback: light ? "#f3ead2" : "#26231d"
    readonly property color card: Qt.rgba(1, 1, 1, light ? .10 : .075)
    readonly property color hover: shade(light ? .055 : .10)
    readonly property color press: shade(light ? .10 : .17)
    readonly property color track: shade(light ? .13 : .17)
    readonly property color thumb: light ? accent : ink(1)

    function firstFont(candidates: var): string {
        const installed = Qt.fontFamilies()
        for (const family of candidates) {
            if (installed.indexOf(family) >= 0)
                return family
        }
        return Qt.application.font.family
    }
    readonly property string uiFont: firstFont(["Segoe UI Variable Text", "Segoe UI Variable",
                                                "Segoe UI", "Inter", "Noto Sans", "DejaVu Sans"])
    readonly property string headingFont: firstFont(["Arial", "Liberation Sans", "Noto Sans",
                                                     "DejaVu Sans"])
}
