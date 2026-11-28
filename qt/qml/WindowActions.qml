import QtQuick

GlassPanel {
    id: actions
    required property Window window
    readonly property bool maximized: window.visibility === Window.Maximized || window.visibility === Window.FullScreen
    objectName: "windowActions"
    width: 118
    height: 44
    radius: 22

    function toggleMaximized() {
        window.toggleMaximized()
    }

    Row {
        anchors.centerIn: parent
        IconButton {
            width: 36
            text: Theme.tr("Minimize", "Свернуть")
            glyph: "minimize"
            onClicked: actions.window.showMinimized()
        }
        IconButton {
            width: 36
            text: actions.maximized ? Theme.tr("Restore", "Восстановить") : Theme.tr("Maximize", "Развернуть")
            glyph: actions.maximized ? "restore" : "maximize"
            onClicked: actions.toggleMaximized()
        }
        IconButton {
            width: 36
            text: Theme.tr("Close", "Закрыть")
            glyph: "close"
            onClicked: actions.window.close()
        }
    }
}
