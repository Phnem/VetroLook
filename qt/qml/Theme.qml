pragma Singleton
import QtQuick

// Vetro Look 3 tokens. Solid surfaces and solid accents: a selected control is
// filled with the accent and carries white type, nothing is a pale wash of it.
// Hues come from the 2.4.1 Tokyo palette (src/theme.cpp). Change them here only.
QtObject {
    id: theme
    property bool light: false
    // The interface follows the system language; Russian or English, as in 2.4.1.
    property bool russian: Qt.uiLanguage.length > 0 ? Qt.uiLanguage.startsWith("ru")
                                                     : Qt.locale().name.startsWith("ru")

    function tr(english: string, russianText: string): string {
        return russian ? russianText : english
    }

    function ink(alpha: real): color {
        return light ? Qt.rgba(.075, .065, .055, alpha) : Qt.rgba(.99, .95, .88, alpha)
    }
    function shade(alpha: real): color {
        return light ? Qt.rgba(0, 0, 0, alpha) : Qt.rgba(1, 1, 1, alpha)
    }

    readonly property color window: light ? "#f3ecdc" : "#0e0d0b"
    readonly property color backdrop: light ? "#d8d2c2" : "#0b0a08"
    readonly property color text: ink(1)
    readonly property color dim: ink(.72)
    readonly property color faint: ink(.46)
    readonly property color accent: light ? "#e2361a" : "#ff4f24"
    readonly property color accentPressed: light ? "#c22c13" : "#e8431b"
    readonly property color accentInk: "#ffffff"
    // A selected segment, chip or row: the accent itself, never a tint of it.
    readonly property color selected: accent
    // Docks and panels: dense, close to opaque, so content under them never
    // reads through as a milky wash.
    readonly property color glass: light ? Qt.rgba(.985, .965, .925, .90) : Qt.rgba(.085, .08, .072, .88)
    readonly property color glassEdge: light ? Qt.rgba(0, 0, 0, .10) : Qt.rgba(1, 1, 1, .09)
    readonly property color glassLift: light ? Qt.rgba(1, 1, 1, .55) : Qt.rgba(1, 1, 1, .035)
    readonly property color glassFallback: light ? "#f7f1e4" : "#161512"
    readonly property color dock: light ? "#fbf7ee" : "#161513"
    // Wells inside a dock: the search field, round buttons, chips at rest.
    readonly property color field: light ? "#ebe3d1" : "#24221e"
    readonly property color fieldHover: light ? "#e2d8c3" : "#2d2a25"
    readonly property color card: light ? "#e8e0cd" : "#1b1a17"
    readonly property color hover: shade(light ? .06 : .08)
    readonly property color press: shade(light ? .11 : .14)
    readonly property color track: light ? "#d9d0bd" : "#3a3731"
    readonly property color thumb: light ? accent : ink(1)
    readonly property color separator: shade(light ? .10 : .08)

    // Vetro Collection MotionTokens, (stiffness, damping ratio) at unit mass.
    readonly property var menuPop: ({ stiffness: 503.6, damping: .72 })
    readonly property var dismiss: ({ stiffness: 700, damping: 1 })
    readonly property var islandWidth: ({ stiffness: 380, damping: .616 })
    readonly property var inputCaret: ({ stiffness: 700, damping: .605 })
    readonly property var inputMorph: ({ stiffness: 300, damping: .577 })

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
