import QtQuick

// A panel that grows out of the dock button that opened it, as the "..."
// panel of Vetro Collection's dock does: scale 0.82 to 1 from the button with
// the opacity following, opened on MotionTokens.menuPop and closed on the
// critically damped dismiss spring. Children go into the padded body.
Item {
    id: popover
    required property FrostBackdrop frost
    property bool open: false
    // Where the scale grows from, in this item's coordinates.
    property real originX: width / 2
    property real originY: height
    property real radius: 24
    property real padding: 8
    default property alias content: body.data
    readonly property real progress: reveal.value
    readonly property real revealScale: .82 + .18 * reveal.value
    signal dismissed()

    visible: reveal.value > 0.003
    opacity: Math.max(0, Math.min(1, reveal.value))
    enabled: open

    transform: Scale {
        origin.x: popover.originX
        origin.y: popover.originY
        xScale: popover.revealScale
        yScale: popover.revealScale
    }

    Spring {
        id: reveal
        target: popover.open ? 1 : 0
        stiffness: popover.open ? Theme.menuPop.stiffness : Theme.dismiss.stiffness
        dampingRatio: popover.open ? Theme.menuPop.damping : Theme.dismiss.damping
        Component.onCompleted: snap(target)
    }

    GlassPanel {
        anchors.fill: parent
        frost: popover.frost
        radius: popover.radius
        backdropScale: popover.revealScale
        origin: Qt.point(popover.x + popover.originX * (1 - backdropScale),
                         popover.y + popover.originY * (1 - backdropScale))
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
