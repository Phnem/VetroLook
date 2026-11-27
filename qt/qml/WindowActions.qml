import QtQuick

GlassPanel {
    id: actions
    required property Window window
    required property color ink
    implicitWidth: 120
    implicitHeight: 44
    radius: 22

    Row {
        anchors.centerIn: parent
        IconButton {
            text: qsTr("Minimize")
            glyph: "minus"
            ink: actions.ink
            onClicked: actions.window.showMinimized()
        }
        IconButton {
            text: actions.window.visibility === Window.Maximized ? qsTr("Restore") : qsTr("Maximize")
            glyph: actions.window.visibility === Window.Maximized ? "restore" : "maximize"
            ink: actions.ink
            onClicked: {
                if (actions.window.visibility === Window.Maximized)
                    actions.window.showNormal()
                else
                    actions.window.showMaximized()
            }
        }
        IconButton {
            text: qsTr("Close")
            glyph: "close"
            ink: actions.ink
            onClicked: actions.window.close()
        }
    }
}
