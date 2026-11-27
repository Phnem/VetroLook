import QtQuick

GlassPanel {
    id: actions
    required property Window window
    readonly property bool maximized: window.visibility === Window.Maximized
    objectName: "windowActions"
    width: 118
    height: 44
    radius: 22

    function toggleMaximized() {
        if (maximized)
            window.showNormal()
        else
            window.showMaximized()
    }

    Row {
        anchors.centerIn: parent
        IconButton {
            width: 36
            text: qsTr("Minimize")
            glyph: "minimize"
            onClicked: actions.window.showMinimized()
        }
        IconButton {
            width: 36
            text: actions.maximized ? qsTr("Restore") : qsTr("Maximize")
            glyph: actions.maximized ? "restore" : "maximize"
            onClicked: actions.toggleMaximized()
        }
        IconButton {
            width: 36
            text: qsTr("Close")
            glyph: "close"
            onClicked: actions.window.close()
        }
    }
}
