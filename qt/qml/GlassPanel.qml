import QtQuick

Item {
    id: panel
    required property FrostBackdrop frost
    required property bool light
    property real radius: 22
    property point backdropPosition: mapToItem(frost, 0, 0)
    // All panels are direct children of the stationary chrome overlay.
    onXChanged: backdropPosition = mapToItem(frost, 0, 0)
    onYChanged: backdropPosition = mapToItem(frost, 0, 0)

    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        y: 2
        radius: panel.radius + 1
        color: "#24000000"
    }

    ShaderEffect {
        anchors.fill: parent
        visible: panel.frost.available
        property variant source: panel.frost.texture
        property size backdropSize: Qt.size(panel.frost.width, panel.frost.height)
        property point panelOffset: panel.backdropPosition
        property size panelSize: Qt.size(width, height)
        property real cornerRadius: panel.radius
        property color tint: panel.light ? Qt.rgba(.99, .95, .86, .36) : Qt.rgba(.16, .14, .115, .28)
        property color edge: panel.light ? Qt.rgba(1, 1, 1, .8) : Qt.rgba(1, 1, 1, .13)
        property color innerEdge: panel.light ? Qt.rgba(1, 1, 1, .34) : Qt.rgba(1, 1, 1, .055)
        fragmentShader: "qrc:/shaders/glass.frag.qsb"
    }

    Rectangle {
        visible: !panel.frost.available
        anchors.fill: parent
        radius: panel.radius
        color: panel.light ? "#f0ebdf" : "#28251f"
        border.color: panel.light ? "#fffaf0" : "#41403a"

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: parent.radius - 1
            color: "transparent"
            border.color: panel.light ? "#faefdf" : "#332f29"
        }
    }
}
