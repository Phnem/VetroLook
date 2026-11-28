import QtQuick

// A row of segments with one solid pill. The pill travels on the spring of
// Vetro Collection's settings switch (MotionTokens.menuPop) and, like its
// thumb, stretches in the middle of the travel and settles back at the end.
FocusScope {
    id: slider
    // [{ text: "...", glyph: "..." }]; the glyph may be empty.
    property var options: []
    property int currentIndex: 0
    property real segmentWidth: 104
    property real stretch: 18
    signal activated(int index)

    readonly property real inset: 4
    implicitWidth: options.length * segmentWidth + inset * 2
    implicitHeight: 44
    activeFocusOnTab: true
    Accessible.role: Accessible.PageTabList

    function select(index: int) {
        if (index < 0 || index >= options.length || index === currentIndex)
            return
        currentIndex = index
        activated(index)
    }
    function mix(a: color, b: color, t: real): color {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t,
                       a.a + (b.a - a.a) * t)
    }

    Keys.onLeftPressed: select(currentIndex - 1)
    Keys.onRightPressed: select(currentIndex + 1)

    // Where the current hop started, for the stretch in its middle.
    property real from: currentIndex
    onCurrentIndexChanged: from = travel.value

    Spring {
        id: travel
        target: slider.currentIndex
        stiffness: Theme.menuPop.stiffness
        dampingRatio: Theme.menuPop.damping
        Component.onCompleted: snap(slider.currentIndex)
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.field
        border.width: slider.activeFocus ? 1.5 : 0
        border.color: Theme.text
    }

    Rectangle {
        id: pill
        objectName: "segmentPill"
        readonly property real distance: travel.target - slider.from
        readonly property real progress: Math.abs(distance) < 0.001 ? 1
            : Math.max(0, Math.min(1, (travel.value - slider.from) / distance))
        readonly property real bulge: slider.stretch * Math.sin(progress * Math.PI)
        x: slider.inset + travel.value * slider.segmentWidth - bulge / 2
        y: slider.inset
        width: slider.segmentWidth + bulge
        height: slider.height - slider.inset * 2
        radius: height / 2
        color: Theme.accent
    }

    Repeater {
        model: slider.options
        Item {
            id: segment
            required property int index
            required property var modelData
            readonly property real nearness: Math.max(0, 1 - Math.abs(travel.value - index))
            readonly property color ink: slider.mix(Theme.dim, Theme.accentInk, nearness)
            x: slider.inset + index * slider.segmentWidth
            y: slider.inset
            width: slider.segmentWidth
            height: slider.height - slider.inset * 2
            Accessible.role: Accessible.PageTab
            Accessible.name: modelData.text
            Accessible.checked: index === slider.currentIndex

            Row {
                anchors.centerIn: parent
                spacing: 8
                Icon {
                    visible: (segment.modelData.glyph || "").length > 0
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 16
                    name: segment.modelData.glyph || ""
                    color: segment.ink
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: segment.modelData.text
                    color: segment.ink
                    font.family: Theme.uiFont
                    font.pixelSize: 13
                    font.weight: Font.Bold
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: slider.select(segment.index)
            }
        }
    }
}
