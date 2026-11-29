import QtQuick

FocusScope {
    id: ruler
    required property int minimum
    required property int maximum
    required property int value
    property int step: 1
    property int majorEvery: 5
    property int majorTickHeight: 26
    property int minorTickHeight: 14
    property real spacing: 14
    readonly property bool moving: track.moving
    readonly property color tickColor: Theme.text
    signal adjusted(int value)

    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.focusable: true
    readonly property int minimumValue: minimum
    readonly property int maximumValue: maximum
    readonly property int stepSize: step
    Accessible.onIncreaseAction: setFromOffset((value - minimum + step) / step * spacing)
    Accessible.onDecreaseAction: setFromOffset((value - minimum - step) / step * spacing)

    function offsetFor(number) {
        return Math.max(minimum, Math.min(maximum, number)) - minimum
    }
    function setFromOffset(pixels) {
        const next = Math.max(minimum, Math.min(maximum, minimum + Math.round(pixels / spacing) * step))
        if (next !== value)
            adjusted(next)
    }
    function align() {
        const destination = offsetFor(value) / step * spacing
        if (track.moving || Math.abs(track.contentX - destination) < .01)
            return
        snap.stop()
        snap.to = destination
        snap.start()
    }
    function stopFlick() {
        track?.cancelFlick()
    }
    onValueChanged: align()
    onTickColorChanged: marks.requestPaint()
    Component.onCompleted: track.contentX = offsetFor(value) / step * spacing
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Home || event.key === Qt.Key_End) {
            stopFlick()
            adjusted(event.key === Qt.Key_Home ? minimum : maximum)
            event.accepted = true
        }
    }
    Keys.onLeftPressed: setFromOffset((value - minimum - step) / step * spacing)
    Keys.onRightPressed: setFromOffset((value - minimum + step) / step * spacing)

    Flickable {
        id: track
        anchors.fill: parent
        contentWidth: width + (ruler.maximum - ruler.minimum) / ruler.step * ruler.spacing
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        acceptedButtons: Qt.LeftButton
        maximumFlickVelocity: 1500
        onDragStarted: ruler.forceActiveFocus(Qt.MouseFocusReason)
        onMovementStarted: snap.stop()
        onMovementEnded: ruler.align()
        onContentXChanged: {
            marks.requestPaint()
            if (moving)
                ruler.setFromOffset(contentX)
        }
    }

    NumberAnimation {
        id: snap
        target: track
        property: "contentX"
        duration: 170
        easing.type: Easing.OutCubic
    }
    Canvas {
        id: marks
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            if (width <= 0)
                return
            const start = Math.max(0, Math.floor((track.contentX - width / 2) / ruler.spacing))
            const end = Math.min(Math.floor((ruler.maximum - ruler.minimum) / ruler.step),
                                 Math.ceil((track.contentX + width / 2) / ruler.spacing))
            ctx.fillStyle = ruler.tickColor
            for (let index = start; index <= end; ++index) {
                const x = width / 2 + index * ruler.spacing - track.contentX
                const number = ruler.minimum + index * ruler.step
                const major = number % ruler.majorEvery === 0
                const extent = major ? ruler.majorTickHeight : ruler.minorTickHeight
                const fade = Math.max(0, Math.min(1, Math.min(x, width - x) / (width * .22)))
                ctx.globalAlpha = (major ? .62 : .32) * fade
                ctx.fillRect(Math.round(x) - 1, (height - extent) / 2, 2, extent)
            }
            ctx.globalAlpha = 1
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: 3
        height: Math.min(ruler.height - 4, 40)
        radius: 1.5
        color: Theme.text
    }
    TapHandler {
        onTapped: (point, button) => {
            ruler.forceActiveFocus()
            ruler.setFromOffset(track.contentX + point.position.x - ruler.width / 2)
        }
    }
    WheelHandler {
        target: null
        onWheel: event => {
            const delta = event.angleDelta.y || event.angleDelta.x
            if (delta === 0)
                return
            track.cancelFlick()
            ruler.setFromOffset((ruler.value - ruler.minimum) / ruler.step * ruler.spacing
                                + Math.sign(delta) * ruler.spacing)
            event.accepted = true
        }
    }
}
