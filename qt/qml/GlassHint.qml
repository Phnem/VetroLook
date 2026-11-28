import QtQuick
import QtQuick.Controls

ToolTip {
    id: hint
    objectName: "glassHint"
    required property Item target
    parent: target
    x: (target.width - width) / 2
    y: target.mapToItem(null, 0, 0).y >= height + 12 ? -height - 8 : target.height + 8
    margins: 8
    leftPadding: 12
    rightPadding: 12
    topPadding: 7
    bottomPadding: 7
    delay: 500
    timeout: -1
    closePolicy: Popup.NoAutoClose

    contentItem: Text {
        text: hint.text
        color: Theme.text
        font.family: Theme.uiFont
        font.pixelSize: 12
        font.weight: Font.DemiBold
    }
    background: GlassPanel {
        radius: height / 2
        interactive: false
    }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 90 } }
}
