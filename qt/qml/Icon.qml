import QtQuick
import QtQuick.Shapes

Item {
    id: icon
    required property string name
    required property color color
    width: 18
    height: 18
    readonly property var paths: ({
        "menu": "M4 6 H20 M4 12 H20 M4 18 H20",
        "back": "M15 5 L8 12 L15 19",
        "next": "M9 5 L16 12 L9 19",
        "minus": "M5 12 H19",
        "plus": "M5 12 H19 M12 5 V19",
        "maximize": "M5 5 H19 V19 H5 Z",
        "restore": "M8 5 H19 V16 M5 8 H16 V19 H5 Z",
        "close": "M6 6 L18 18 M18 6 L6 18",
        "search": "M10 17 A7 7 0 1 1 10 3 A7 7 0 1 1 10 17 Z M15 15 L21 21",
        "photos": "M4 4 H9 V9 H4 Z M15 4 H20 V9 H15 Z M4 15 H9 V20 H4 Z M15 15 H20 V20 H15 Z",
        "info": "M12 21 A9 9 0 1 1 12 3 A9 9 0 1 1 12 21 Z M12 11 V16 M12 7.5 V8",
        "fit": "M9 4 H4 V9 M15 4 H20 V9 M20 15 V20 H15 M4 15 V20 H9"
    })

    Shape {
        anchors.fill: parent
        viewBox: Qt.rect(0, 0, 24, 24)
        ShapePath {
            fillColor: "transparent"
            strokeColor: icon.color
            strokeWidth: 1.9
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.paths[icon.name] || "" }
        }
    }
}
