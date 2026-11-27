import QtQuick
import QtQuick.Shapes

// The 24-unit stroke paths of the 2.4.1 interface (src/theme.cpp).
Item {
    id: icon
    required property string name
    property color color: Theme.text
    width: 20
    height: 20

    readonly property var paths: ({
        "back": "M15 5 L8.2 12 L15 19",
        "chevron": "M9.6 5.4 L16.2 12 L9.6 18.6",
        "chevronLeft": "M14.4 5.4 L7.8 12 L14.4 18.6",
        "minus": "M5.5 12 L18.5 12",
        "plus": "M12 5.5 L12 18.5 M5.5 12 L18.5 12",
        "info": "M12 3.2 C16.85 3.2 20.8 7.15 20.8 12 C20.8 16.85 16.85 20.8 12 20.8 C7.15 20.8 3.2 16.85 3.2 12 C3.2 7.15 7.15 3.2 12 3.2 Z M12 10.6 L12 16.4 M12 7.3 L12 8.4",
        "copy": "M9 8.4 L19.6 8.4 L19.6 20 L9 20 Z M15.4 8.4 L15.4 4 L4.4 4 L4.4 15.2 L9 15.2",
        "heart": "M12 20.6 C12 20.6 3.4 15.1 3.4 9.3 C3.4 6.4 5.7 4 8.6 4 C10.3 4 11.5 5 12 6.1 C12.5 5 13.7 4 15.4 4 C18.3 4 20.6 6.4 20.6 9.3 C20.6 15.1 12 20.6 12 20.6 Z",
        "rotate": "M12 3.6 C16.65 3.6 20.4 7.35 20.4 12 C20.4 16.65 16.65 20.4 12 20.4 C7.35 20.4 3.6 16.65 3.6 12 C3.6 9.55 4.65 7.35 6.35 5.8 M9.2 1.1 L12.5 3.6 L9.2 6.1",
        "expand": "M4.5 9.5 L4.5 4.5 L9.5 4.5 M14.5 4.5 L19.5 4.5 L19.5 9.5 M19.5 14.5 L19.5 19.5 L14.5 19.5 M9.5 19.5 L4.5 19.5 L4.5 14.5",
        "compress": "M9.5 4.5 L9.5 9.5 L4.5 9.5 M14.5 4.5 L14.5 9.5 L19.5 9.5 M19.5 14.5 L14.5 14.5 L14.5 19.5 M4.5 14.5 L9.5 14.5 L9.5 19.5",
        "dots": "M4.8 12 L5.6 12 M11.6 12 L12.4 12 M18.4 12 L19.2 12",
        "minimize": "M5.5 12.5 L18.5 12.5",
        "maximize": "M5.5 5.5 L18.5 5.5 L18.5 18.5 L5.5 18.5 Z",
        "restore": "M8 8 L8 4.6 L19.4 4.6 L19.4 16 L16 16 M4.6 8 L16 8 L16 19.4 L4.6 19.4 Z",
        "close": "M6.2 6.2 L17.8 17.8 M17.8 6.2 L6.2 17.8",
        "menu": "M3.6 6 L20.4 6 M3.6 12 L20.4 12 M3.6 18 L20.4 18",
        "search": "M10.8 4.4 C14.89 4.4 18.2 7.71 18.2 11.8 C18.2 15.89 14.89 19.2 10.8 19.2 C6.71 19.2 3.4 15.89 3.4 11.8 C3.4 7.71 6.71 4.4 10.8 4.4 Z M16.2 17.2 L21 22",
        "sort": "M4.2 6.8 L19.8 6.8 M4.2 12 L14.4 12 M4.2 17.2 L9.6 17.2",
        "filter": "M3.6 5 L20.4 5 L14 13.2 L14 19.4 L10 19.4 L10 13.2 Z",
        "folder": "M3.6 8 C3.6 6.8 4.6 5.8 5.8 5.8 L9.6 5.8 L11.6 7.8 L18.2 7.8 C19.4 7.8 20.4 8.8 20.4 10 L20.4 17 C20.4 18.2 19.4 19.2 18.2 19.2 L5.8 19.2 C4.6 19.2 3.6 18.2 3.6 17 Z",
        "grid": "M4 4.4 L10.2 4.4 L10.2 10.6 L4 10.6 Z M13.8 4.4 L20 4.4 L20 10.6 L13.8 10.6 Z M4 13.8 L10.2 13.8 L10.2 20 L4 20 Z M13.8 13.8 L20 13.8 L20 20 L13.8 20 Z"
    })

    Shape {
        width: 24
        height: 24
        scale: icon.width / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "transparent"
            strokeColor: icon.color
            strokeWidth: 1.7
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.paths[icon.name] || "" }
        }
    }
}
