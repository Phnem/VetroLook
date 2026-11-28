import QtQuick
import QtQuick.Controls

// A text command or segment: optional icon, label, selected state.
Button {
    id: button
    property string glyph: ""
    property bool selected: false
    readonly property color ink: selected ? Theme.accentInk : Theme.text
    implicitHeight: 36
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: text
    Keys.onReturnPressed: clicked()

    scale: down ? .97 : 1
    Behavior on scale { NumberAnimation { duration: button.down ? 60 : 180; easing.type: Easing.OutCubic } }

    contentItem: Item {
        opacity: button.enabled ? 1 : .45
        Row {
            anchors.centerIn: parent
            spacing: 14
            Icon {
                visible: button.glyph.length > 0
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                name: button.glyph
                color: button.ink
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                color: button.ink
                font.family: Theme.uiFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }
    }

    background: Rectangle {
        radius: height / 2
        color: button.selected ? Theme.selected
             : button.down ? Theme.press : button.hovered ? Theme.hover : "transparent"
        border.width: button.visualFocus ? 1.5 : 0
        border.color: Theme.text
    }
}
