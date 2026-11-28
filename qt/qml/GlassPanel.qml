import QtQuick

// The one material of the interface: local blur, neutral tint, grain, outer edge,
// inner highlight and a soft shadow. It also swallows pointer input, so nothing
// scrolled underneath can be clicked through it.
Item {
    id: panel
    property FrostBackdrop frost: null
    property real radius: 22
    property bool interactive: true
    // Position inside the backdrop. A panel that is a direct child of an item
    // covering the backdrop needs no change.
    property point origin: Qt.point(x, y)
    property real backdropScale: 1

    Repeater {
        model: [0.10, 0.06, 0.03]
        Rectangle {
            required property int index
            required property real modelData
            readonly property real spread: index * 2 + 2
            x: -spread
            y: -spread + 2
            width: panel.width + spread * 2
            height: panel.height + spread * 2
            radius: panel.radius + spread
            color: "transparent"
            border.width: 2
            border.color: Qt.rgba(0, 0, 0, modelData)
        }
    }

    ShaderEffect {
        anchors.fill: parent
        visible: panel.frost?.running ?? false
        property var source: panel.frost?.texture ?? null
        property size backdropSize: panel.frost ? Qt.size(panel.frost.width, panel.frost.height) : Qt.size(1, 1)
        property point panelOffset: panel.origin
        property size panelSize: Qt.size(width, height)
        property real backdropScale: panel.backdropScale
        property real cornerRadius: Math.min(panel.radius, width / 2, height / 2)
        property color tint: Theme.glass
        property color edge: Theme.glassEdge
        property color innerEdge: Theme.glassLift
        fragmentShader: "qrc:/shaders/shaders/glass.frag.qsb"
    }

    Rectangle {
        visible: !(panel.frost?.running ?? false)
        anchors.fill: parent
        radius: panel.radius
        color: Theme.glassFallback
        border.color: Theme.glassEdge

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: Math.max(0, parent.radius - 1)
            color: "transparent"
            border.color: Theme.glassLift
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: panel.interactive
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }
}
