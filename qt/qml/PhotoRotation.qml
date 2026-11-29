import QtQuick

Item {
    id: rotate
    property real angle: 0
    property real depth: 1
    property real destination: 0
    property bool dragging: false
    readonly property real dragScale: dragging ? .92 : 1
    property real smoothDragScale: dragScale
    readonly property real scaleFactor: depth * smoothDragScale
    readonly property bool running: turn.running || follow.running
    signal completed()

    Behavior on smoothDragScale { NumberAnimation { duration: 155; easing.type: Easing.OutCubic } }

    function animate(next) {
        turn.stop()
        follow.stop()
        settle.stop()
        destination = next
        if (Math.abs(angle - next) < .01 && Math.abs(depth - 1) < .01) {
            completed()
            return
        }
        turn.start()
    }
    function track(next) {
        turn.stop()
        follow.stop()
        follow.to = next
        follow.start()
        if (Math.abs(depth - 1) > .001 && !settle.running)
            settle.start()
    }
    function reset() {
        turn.stop()
        follow.stop()
        settle.stop()
        angle = 0
        depth = 1
        destination = 0
    }
    SequentialAnimation {
        id: turn
        NumberAnimation { target: rotate; property: "depth"; to: .79; duration: 125; easing.type: Easing.OutCubic }
        NumberAnimation { target: rotate; property: "angle"; to: rotate.destination; duration: 255; easing.type: Easing.InOutCubic }
        NumberAnimation { target: rotate; property: "depth"; to: 1; duration: 165; easing.type: Easing.OutCubic }
        onFinished: rotate.completed()
    }
    NumberAnimation {
        id: follow
        target: rotate
        property: "angle"
        duration: 80
        easing.type: Easing.OutCubic
    }
    NumberAnimation {
        id: settle
        target: rotate
        property: "depth"
        to: 1
        duration: 150
        easing.type: Easing.OutCubic
    }
}
