import QtQuick
import VetroLook.Shell

Window {
    id: window
    required property ViewerSession session
    required property GalleryModel gallery
    property bool startLight: false
    readonly property bool floating: visibility === Window.Windowed
    readonly property bool viewing: session.state !== ViewerSession.Closed
    readonly property real cornerRadius: floating && GraphicsInfo.api !== GraphicsInfo.Software ? 26 : 0

    width: 1280
    height: 800
    minimumWidth: 800
    minimumHeight: 560
    visible: true
    title: viewing ? session.title + " — Vetro Look" : "Vetro Look"
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    Component.onCompleted: Theme.light = startLight
    onViewingChanged: {
        if (!viewing)
            library.restoreFocus()
    }

    Shortcut {
        sequence: "Ctrl+T"
        onActivated: Theme.light = !Theme.light
    }
    Shortcut {
        sequence: "F11"
        onActivated: window.visibility === Window.FullScreen ? window.showNormal() : window.showFullScreen()
    }
    Shortcut {
        sequences: [StandardKey.Quit, "Ctrl+W"]
        onActivated: window.close()
    }

    Connections {
        target: window.session
        function onSelectionChanged() {
            if (window.session.currentId.length > 0)
                library.remember(window.session.currentId)
        }
    }

    Item {
        id: surface
        anchors.fill: parent
        layer.enabled: window.cornerRadius > 0
        layer.effect: ShaderEffect {
            property size itemSize: Qt.size(surface.width, surface.height)
            property real cornerRadius: window.cornerRadius
            property size cropScale: Qt.size(1, 1)
            fragmentShader: "qrc:/shaders/shaders/rounded.frag.qsb"
        }

        LibraryView {
            id: library
            objectName: "library"
            anchors.fill: parent
            visible: !window.viewing
            window: window
            session: window.session
            gallery: window.gallery
        }

        PhotoViewer {
            id: viewer
            objectName: "viewer"
            anchors.fill: parent
            visible: window.viewing
            window: window
            session: window.session
            gallery: window.gallery
        }

        Rectangle {
            anchors.fill: parent
            radius: window.cornerRadius
            color: "transparent"
            visible: window.floating
            border.color: Qt.rgba(1, 1, 1, .12)
        }
    }

    ResizeHandles {
        anchors.fill: parent
        visible: window.floating
        window: window
    }
}
