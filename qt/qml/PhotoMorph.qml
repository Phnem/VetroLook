import QtQuick
import VetroLook.Shell

Item {
    id: morph
    required property ViewerSession session
    required property LibraryView library
    required property PhotoViewer viewer

    property string phase: ""
    property string assetId: ""
    property real progress: 1
    property rect tile
    property rect photo
    readonly property bool active: phase.length > 0
    readonly property bool showFrame: tile.width > 0 && (phase === "opening" || phase === "closing")
    visible: showFrame

    function reset() {
        motion.stop()
        phase = ""
    }

    function open(id) {
        tile = library.photoTile(id, morph, false)
        if (tile.width > 0) {
            assetId = id
            progress = 0
            phase = "loading"
        }
        session.open(id)
    }

    function beginOpening() {
        if (phase !== "loading")
            return
        if (viewer.video || session.state === ViewerSession.Failed) {
            reset()
        } else if (viewer.ready) {
            photo = viewer.photoBounds
            animate("opening", 1)
        }
    }

    function close() {
        if (phase === "closing" || phase === "returning")
            return
        if (!viewer.ready) {
            reset()
            session.close()
        } else if (phase === "opening" && viewer.zoom === 1 && viewer.turns % 4 === 0) {
            animate("closing", 0)
        } else {
            motion.stop()
            assetId = session.currentId
            progress = 1
            phase = "returning"
            Qt.callLater(beginClosing)
        }
    }

    function beginClosing() {
        if (phase !== "returning")
            return
        const target = library.photoTile(assetId, morph, true)
        // A changed composition fades from its current position.
        tile = viewer.zoom === 1 && viewer.turns % 4 === 0 && !viewer.hasEdits && !viewer.rotationInProgress
             ? target : Qt.rect(0, 0, 0, 0)
        photo = viewer.photoBounds
        animate("closing", 0)
    }

    function animate(nextPhase, destination) {
        motion.stop()
        phase = nextPhase
        motion.to = destination
        motion.duration = Math.max(80, 260 * Math.abs(progress - destination))
        motion.start()
    }

    function blend(from, to) {
        return from + (to - from) * progress
    }

    Connections {
        target: morph.session
        function onStateChanged() { Qt.callLater(morph.beginOpening) }
        function onSelectionChanged() {
            if (morph.active && morph.session.currentId !== morph.assetId)
                morph.reset()
        }
    }

    NumberAnimation on progress {
        id: motion
        running: false
        easing.type: Easing.InOutCubic
        onFinished: {
            if (morph.phase === "closing")
                morph.session.close()
            morph.reset()
        }
    }

    Item {
        id: openingFrame
        property real rounding: morph.blend(morph.library.insideFolder ? 16 : 14, 0)
        x: morph.blend(morph.tile.x, morph.photo.x)
        y: morph.blend(morph.tile.y, morph.photo.y)
        width: morph.blend(morph.tile.width, morph.photo.width)
        height: morph.blend(morph.tile.height, morph.photo.height)
        clip: true
        layer.enabled: morph.showFrame && rounding > .1 && GraphicsInfo.api !== GraphicsInfo.Software
        layer.effect: ShaderEffect {
            property size itemSize: Qt.size(openingFrame.width, openingFrame.height)
            property real cornerRadius: openingFrame.rounding
            property size cropScale: Qt.size(1, 1)
            fragmentShader: "qrc:/shaders/shaders/rounded.frag.qsb"
        }
        FrameView {
            anchors.centerIn: parent
            readonly property real scaleToCover: morph.photo.width > 0 && morph.photo.height > 0
                ? Math.max(parent.width / morph.photo.width, parent.height / morph.photo.height) : 0
            width: morph.photo.width * scaleToCover
            height: morph.photo.height * scaleToCover
            image: morph.session.frame
        }
    }
}
