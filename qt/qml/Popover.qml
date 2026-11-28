import QtQuick

// A panel that grows out of the dock button that opened it, as the "..."
// panel of Vetro Collection's dock does: scale 0.82 to 1 from the button with
// the opacity following, opened on MotionTokens.menuPop and closed on the
// critically damped dismiss spring. Children go into the padded body.
Item {
    id: popover
    property bool open: false
    // Where the scale grows from, in this item's coordinates.
    property real originX: width / 2
    property real originY: height
    property real radius: 24
    property real padding: 8
    default property alias content: body.data
    readonly property real progress: reveal.value
    signal dismissed()

    visible: reveal.value > 0.003
    opacity: Math.max(0, Math.min(1, reveal.value))
    enabled: open

    transform: Scale {
        origin.x: popover.originX
        origin.y: popover.originY
        xScale: .82 + .18 * reveal.value
        yScale: .82 + .18 * reveal.value
    }

    Spring {
        id: reveal
        target: popover.open ? 1 : 0
        stiffness: popover.open ? Theme.menuPop.stiffness : Theme.dismiss.stiffness
        dampingRatio: popover.open ? Theme.menuPop.damping : Theme.dismiss.damping
        Component.onCompleted: snap(target)
    }

    // A soft shadow under a solid panel.
    Repeater {
        model: [0.16, 0.09, 0.04]
        Rectangle {
            required property int index
            required property real modelData
            readonly property real spread: index * 3 + 3
            x: -spread
            y: -spread + 6
            width: popover.width + spread * 2
            height: popover.height + spread * 2
            radius: popover.radius + spread
            color: "transparent"
            border.width: 3
            border.color: Qt.rgba(0, 0, 0, modelData)
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: popover.radius
        color: Theme.dock
        border.width: 1
        border.color: Theme.glassEdge
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }
    Item {
        id: body
        x: popover.padding
        y: popover.padding
        width: popover.width - popover.padding * 2
        height: popover.height - popover.padding * 2
    }
    Keys.onEscapePressed: dismissed()
}
