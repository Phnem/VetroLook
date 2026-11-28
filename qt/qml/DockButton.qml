import QtQuick
import QtQuick.Controls

// A round dock button. Its menu open, it fills with the accent; a dot
// marks a setting that differs from the default while the menu is closed.
Button {
    id: button
    required property string glyph
    property bool active: false
    property bool marked: false
    property bool glassBacked: false
    implicitWidth: 44
    implicitHeight: 44
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    display: AbstractButton.IconOnly
    Accessible.name: text
    Keys.onReturnPressed: clicked()

    scale: down ? .94 : 1
    Behavior on scale { NumberAnimation { duration: button.down ? 60 : 200; easing.type: Easing.OutBack } }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: button.glyph
            color: button.active ? Theme.accentInk : Theme.text
        }
    }
    background: Rectangle {
        radius: height / 2
        color: button.active ? (button.down ? Theme.accentPressed : Theme.accent)
             : button.down ? Theme.press : button.hovered ? Theme.fieldHover
                           : button.glassBacked ? "transparent" : Theme.field
        border.width: button.visualFocus ? 1.5 : 0
        border.color: Theme.text
        Behavior on color { ColorAnimation { duration: 140 } }

        Rectangle {
            visible: button.marked && !button.active
            x: parent.width - width - 7
            y: 7
            width: 9
            height: 9
            radius: 4.5
            color: Theme.accent
            border.width: 2
            border.color: Theme.glassFallback
        }
    }

    GlassHint {
        target: button
        text: button.text
        visible: button.hovered && text.length > 0 && !button.active && !button.down
    }
}
