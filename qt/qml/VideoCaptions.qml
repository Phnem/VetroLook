import QtQuick

GlassPanel {
    id: caption
    property string cue: ""
    property string displayed: ""
    property real bottomMargin: 40
    property bool compact: false

    interactive: false
    opacity: cue.length > 0 ? 1 : 0
    visible: opacity > .003
    radius: compact ? 12 : 19
    x: (parent.width - width) / 2
    y: parent.height - height - bottomMargin
    width: Math.min(parent.width * .88, Math.max(44, line.implicitWidth + 28))
    height: Math.max(30, line.implicitHeight + (compact ? 12 : 20))
    Behavior on opacity { NumberAnimation { duration: 185; easing.type: Easing.OutCubic } }
    Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    Behavior on bottomMargin { NumberAnimation { duration: 185; easing.type: Easing.OutCubic } }
    onCueChanged: if (cue.length) displayed = cue

    Text {
        id: line
        anchors.centerIn: parent
        width: Math.min(caption.parent.width * .88 - 28, implicitWidth)
        text: caption.displayed
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.light ? "#201d18" : "#fff8ed"
        font.family: Theme.uiFont
        font.pixelSize: caption.compact ? 13 : 21
        font.weight: Font.Medium
    }
}
