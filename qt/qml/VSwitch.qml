import QtQuick

// The settings switch of Vetro Collection (IosSwitch): a 51 by 31 track, a
// 27 px thumb with 20 px of travel on MotionTokens.menuPop, and a thumb that
// stretches by up to 9 px in the middle of its travel.
Item {
    id: toggle
    property bool checked: false
    property bool interactive: true
    signal toggled(bool checked)
    implicitWidth: 51
    implicitHeight: 31
    opacity: enabled ? 1 : .4
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked

    Spring {
        id: progress
        target: toggle.checked ? 1 : 0
        stiffness: Theme.menuPop.stiffness
        dampingRatio: Theme.menuPop.damping
        Component.onCompleted: snap(target)
    }
    readonly property real p: Math.max(0, Math.min(1, progress.value))

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Qt.rgba(Theme.track.r + (Theme.accent.r - Theme.track.r) * toggle.p,
                       Theme.track.g + (Theme.accent.g - Theme.track.g) * toggle.p,
                       Theme.track.b + (Theme.accent.b - Theme.track.b) * toggle.p, 1)
    }
    Rectangle {
        readonly property real stretch: 9 * Math.sin(toggle.p * Math.PI)
        readonly property real center: 2 + 27 / 2 + 20 * progress.value
        x: center - width / 2
        y: 2
        width: 27 + stretch
        height: 27
        radius: height / 2
        color: "#ffffff"
    }
    MouseArea {
        anchors.fill: parent
        enabled: toggle.interactive
        cursorShape: Qt.PointingHandCursor
        onClicked: toggle.toggled(!toggle.checked)
    }
}
