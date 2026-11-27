import QtQuick
import QtQuick.Controls

Button {
    id: button
    required property string glyph
    required property color ink
    implicitWidth: 40
    implicitHeight: 40
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    display: AbstractButton.IconOnly
    Accessible.name: text

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: button.glyph
            color: button.ink
            opacity: button.enabled ? 1 : .38
        }
    }

    background: Rectangle {
        anchors.margins: 3
        radius: height / 2
        color: button.down ? "#38ffffff" : button.hovered ? "#24ffffff" : "transparent"
        border.width: button.visualFocus ? 1 : 0
        border.color: button.ink
    }

    ToolTip.visible: hovered && text.length > 0
    ToolTip.text: text
    ToolTip.delay: 650
}
