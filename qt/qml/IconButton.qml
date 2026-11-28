import QtQuick
import QtQuick.Controls

// An icon in a transparent hit zone; the plate appears on hover, press or focus.
Button {
    id: button
    required property string glyph
    property color ink: Theme.dim
    property bool selected: false
    implicitWidth: 40
    implicitHeight: 40
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    display: AbstractButton.IconOnly
    Accessible.name: text
    Keys.onReturnPressed: clicked()

    scale: down ? .96 : 1
    Behavior on scale { NumberAnimation { duration: button.down ? 60 : 180; easing.type: Easing.OutCubic } }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: button.glyph
            color: button.selected ? Theme.accentInk : button.hovered ? Theme.text : button.ink
            opacity: button.enabled ? 1 : .38
        }
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: 3
            radius: height / 2
            color: button.selected ? Theme.accent : button.down ? Theme.press : button.hovered ? Theme.hover : "transparent"
            border.width: button.visualFocus ? 1.5 : 0
            border.color: Theme.text
        }
    }

    GlassHint {
        target: button
        text: button.text
        visible: button.hovered && text.length > 0 && !button.down
    }
}
