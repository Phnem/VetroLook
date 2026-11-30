import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import VetroLook.Shell

// The photo under floating glass. Geometry follows docs/assets/viewer.webp.
FocusScope {
    id: viewer
    required property Window window
    required property ViewerSession session
    required property GalleryModel gallery

    property real zoomGoal: 1
    property point panGoal: Qt.point(0, 0)
    readonly property real zoom: zoomMotion.value
    readonly property point pan: clampPan(Qt.point(panX.value, panY.value), zoom)
    property int turns: 0  // Quarter turns, clockwise.
    property bool chromeShown: true
    property bool hidePhoto: false
    property string viewedId: ""
    property double lastNavigation: 0
    property int direction: 0
    property bool smoothStrip: false
    property bool waitingForSlide: false
    property bool sliding: false
    property real slideProgress: 0
    property rect outgoingBounds
    property real outgoingAngle: 0
    property string openPanel: ""
    property var detailRows: []
    property string notification: ""
    readonly property bool editing: editorLoader.active
    readonly property bool hasEdits: editing && edits.dirty
    readonly property string toolMode: editorLoader.item?.tool ?? ""
    property int pendingTurns: 0
    property real pendingEditorAngle: 0
    readonly property bool rotationInProgress: rotationMotion.running || Math.abs(rotationMotion.angle) > .01
    signal closeRequested()

    property bool playingMotion: false
    readonly property bool video: session.videoPath.length > 0 || (playingMotion && session.motionPath.length > 0)
    readonly property var player: videoLoader.item
    readonly property bool ready: !video && session.state === ViewerSession.Ready
    readonly property bool failed: session.state === ViewerSession.Failed
                                   || (player?.errorText.length ?? 0) > 0
    readonly property size natural: editing ? edits.size : session.frameSize
    readonly property real visibleAngle: (editing ? 0 : turns * 90) + rotationMotion.angle
    readonly property real cosine: Math.abs(Math.cos(visibleAngle * Math.PI / 180))
    readonly property real sine: Math.abs(Math.sin(visibleAngle * Math.PI / 180))
    readonly property real shownWidth: natural.width * cosine + natural.height * sine
    readonly property real shownHeight: natural.height * cosine + natural.width * sine
    property real toolTop: toolMode.length > 0 ? 70 : 0
    property real toolBottom: toolMode === "rotate" ? 112 : toolMode.length > 0 ? 16 : 0
    property real toolSide: toolMode.length > 0 ? 16 : 0
    readonly property real viewWidth: Math.max(1, width - 2 * toolSide)
    readonly property real viewHeight: Math.max(1, height - toolTop - toolBottom)
    readonly property real centreY: (height + toolTop - toolBottom) / 2
    readonly property real fitScale: shownWidth > 0 && shownHeight > 0
        ? Math.min(viewWidth / shownWidth, viewHeight / shownHeight) : 1
    readonly property real pixelScale: fitScale * zoom * rotationMotion.scaleFactor
    readonly property bool fitted: Math.abs(zoomGoal - 1) < .001
    readonly property real coverZoom: shownWidth > 0 && shownHeight > 0
        ? Math.max(viewWidth / shownWidth, viewHeight / shownHeight) / fitScale : 1
    readonly property real minZoom: Math.min(1, .1 / fitScale)
    readonly property real maxZoom: Math.max(1, 16 / fitScale)
    readonly property bool wide: width >= 1100
    readonly property rect photoBounds: Qt.rect(photoFrame.x, photoFrame.y, photoFrame.width, photoFrame.height)

    Behavior on toolTop { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
    Behavior on toolBottom { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
    Behavior on toolSide { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

    PhotoRotation {
        id: rotationMotion
        dragging: editorLoader.item?.scrubbing ?? false
        onCompleted: viewer.commitRotation()
    }

    component AccentSlider: Slider {
        id: slider
        focusPolicy: Qt.TabFocus
        background: Rectangle {
            x: slider.leftPadding
            y: (slider.height - height) / 2
            width: slider.availableWidth
            height: 4
            radius: 2
            color: Theme.track
            Rectangle {
                width: slider.visualPosition * parent.width
                height: parent.height
                radius: 2
                color: Theme.accent
            }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
            y: (slider.height - height) / 2
            width: 14
            height: 14
            radius: 7
            color: Theme.thumb
            border.width: slider.visualFocus ? 2 : 0
            border.color: Theme.text
        }
    }

    Spring { id: zoomMotion; target: viewer.zoomGoal; stiffness: 820; dampingRatio: 1 }
    Spring { id: panX; target: viewer.panGoal.x; stiffness: 820; dampingRatio: 1; precision: .15 }
    Spring { id: panY; target: viewer.panGoal.y; stiffness: 820; dampingRatio: 1; precision: .15 }

    function clampPan(point, scale) {
        const x = Math.max(0, (shownWidth * fitScale * scale - viewWidth) / 2)
        const y = Math.max(0, (shownHeight * fitScale * scale - viewHeight) / 2)
        return Qt.point(Math.max(-x, Math.min(x, point.x)), Math.max(-y, Math.min(y, point.y)))
    }
    function setView(scale, point, snap) {
        zoomGoal = scale
        panGoal = clampPan(point, scale)
        if (snap) {
            zoomMotion.snap(zoomGoal)
            panX.snap(panGoal.x)
            panY.snap(panGoal.y)
        }
    }

    // Both targets use the same spring, so the point under the pointer stays put.
    function zoomTo(value, anchor) {
        const next = Math.max(minZoom, Math.min(maxZoom, value))
        const factor = next / zoomGoal
        const centre = Qt.point(width / 2, centreY)
        const from = anchor === undefined ? centre : anchor
        const moved = Qt.point(from.x - centre.x - (from.x - centre.x - panGoal.x) * factor,
                               from.y - centre.y - (from.y - centre.y - panGoal.y) * factor)
        setView(next, moved, false)
    }
    function fit(snap) {
        setView(1, Qt.point(0, 0), snap === true)
    }
    function fill() {
        setView(coverZoom, Qt.point(0, 0), false)
    }
    function toggleFill() {
        if (fitted)
            fill()
        else
            fit()
    }
    function rotate(step) {
        if (!ready || toolMode.length > 0)
            return
        if (pendingEditorAngle !== 0)
            commitRotation()
        pendingTurns += step
        fit()
        rotationMotion.animate(pendingTurns * 90)
    }
    function finishEditorRotation(angle, accepted) {
        pendingEditorAngle = accepted ? angle : 0
        rotationMotion.animate(pendingEditorAngle)
    }
    function commitRotation() {
        if (pendingEditorAngle !== 0) {
            edits.rotateDegrees(pendingEditorAngle)
            pendingEditorAngle = 0
        } else if (pendingTurns !== 0) {
            if (editing)
                edits.rotate(pendingTurns)
            else
                turns = ((turns + pendingTurns) % 4 + 4) % 4
            pendingTurns = 0
        } else {
            return
        }
        rotationMotion.reset()
        fit(true)
    }
    onToolModeChanged: {
        if (toolMode.length > 0) {
            commitRotation()
            rotationMotion.reset()
        }
    }
    function stopSlide() {
        slideMotion.stop()
        waitingForSlide = false
        sliding = false
        outgoing.image = emptyFrame.image
    }
    function navigate(row, repeated) {
        const id = gallery.idAt(row)
        if (id.length === 0 || id === session.currentId)
            return
        const now = Date.now()
        direction = Math.sign(row - session.currentRow)
        smoothStrip = !repeated && now - lastNavigation >= 185
                      && Math.abs(row - session.currentRow) === 1
        lastNavigation = now
        stopSlide()
        if (smoothStrip && ready && !hidePhoto) {
            outgoingBounds = photoBounds
            outgoingAngle = visibleAngle
            outgoing.image = photoFrame.image
            slideProgress = 0
            waitingForSlide = true
        }
        session.open(id)
        finishNavigation()
    }
    function finishNavigation() {
        if (!waitingForSlide || session.state === ViewerSession.Loading)
            return
        waitingForSlide = false
        if (!ready) {
            stopSlide()
            return
        }
        sliding = true
        slideMotion.start()
    }
    function toggleInformation() {
        if (openPanel === "info") {
            openPanel = ""
            return
        }
        session.loadMetadata()
        updateInformation()
        openPanel = "info"
    }
    function updateInformation() {
        const d = session.details()
        const metadata = d.metadata
        const locale = Qt.locale(Theme.russian ? "ru_RU" : "en_US")
        detailRows = [
            { label: Theme.tr("Name", "Имя"), value: d.name },
            { label: Theme.tr("Dimensions", "Размер изображения"), value: d.size.width + " × " + d.size.height },
            { label: Theme.tr("Format", "Формат"), value: d.type },
            { label: Theme.tr("File size", "Размер файла"), value: d.bytes > 0 ? locale.formattedDataSize(d.bytes) : "" },
            { label: Theme.tr("Modified", "Изменён"), value: d.bytes > 0 ? d.modified.toLocaleString(locale, Locale.ShortFormat) : "" },
            { label: Theme.tr("Camera", "Камера"), value: String(metadata["IFD0:Model"] ?? "") },
            { label: Theme.tr("Captured", "Снято"), value: String(metadata["ExifIFD:DateTimeOriginal"] ?? "") },
            { label: Theme.tr("Title", "Заголовок"), value: String(metadata["XMP-dc:Title"] ?? metadata["IPTC:ObjectName"] ?? "") },
            { label: Theme.tr("Author", "Автор"), value: String(metadata["XMP-dc:Creator"] ?? metadata["IPTC:By-line"] ?? metadata["IFD0:Artist"] ?? "") },
            { label: Theme.tr("Description", "Описание"), value: String(metadata["XMP-dc:Description"] ?? metadata["IPTC:Caption-Abstract"] ?? "") },
            { label: Theme.tr("Keywords", "Ключевые слова"), value: String(metadata["XMP-dc:Subject"] ?? metadata["IPTC:Keywords"] ?? "") }
        ].filter(row => row.value.length > 0)
    }
    function notify(message) {
        notification = message
        noticeTimer.restart()
    }
    function startEditing() {
        if (openPanel === "edit") {
            openPanel = ""
            return
        }
        commitRotation()
        if (!editing) {
            edits.begin(session.frame, session.filePath, turns)
            editorLoader.active = true
        }
        openPanel = "edit"
        forceActiveFocus()
    }
    function copyPhoto() {
        if (ready && hasEdits)
            edits.copyDraft()
        else if (ready)
            edits.copyPhoto(session.frame, session.filePath, turns)
    }
    function showChrome() {
        chromeShown = true
        if (video)
            leaveDelay.restart()
        else
            leaveDelay.stop()
    }
    function handleVideoKey(event) {
        if (!player || event.modifiers & (Qt.AltModifier | Qt.MetaModifier))
            return false
        const control = event.modifiers & Qt.ControlModifier
        const shift = event.modifiers & Qt.ShiftModifier
        if (control) {
            if (event.key !== Qt.Key_Left && event.key !== Qt.Key_Right)
                return false
            navigate(session.currentRow + (event.key === Qt.Key_Right ? 1 : -1), event.isAutoRepeat)
            return true
        }
        switch (event.key) {
        case Qt.Key_Space: player.togglePlayback(); break
        case Qt.Key_Left:
        case Qt.Key_Right:
            const direction = event.key === Qt.Key_Right ? 1 : -1
            if (shift)
                player.stepFrame(direction)
            else
                player.seekBy(direction * transport.seekStep)
            break
        case Qt.Key_Period: player.stepFrame(1); break
        case Qt.Key_Comma: player.stepFrame(-1); break
        case Qt.Key_PageUp: player.jumpChapter(-1); break
        case Qt.Key_PageDown: player.jumpChapter(1); break
        case Qt.Key_Z: transport.delay(true, shift ? .1 : -.1); break
        case Qt.Key_X: transport.delay(false, shift ? .1 : -.1); break
        case Qt.Key_L: if (!event.isAutoRepeat) transport.showLoop(); break
        case Qt.Key_S: if (!event.isAutoRepeat) transport.captureFrame(); break
        case Qt.Key_M: if (!event.isAutoRepeat) player.toggleMute(); break
        case Qt.Key_P: if (!event.isAutoRepeat) window.toggleVideoPip(player.videoSize); break
        case Qt.Key_T: if (window.videoPip && !event.isAutoRepeat) window.toggleVideoPin(); else return false; break
        case Qt.Key_0:
        case Qt.Key_1: player.setZoom(1); break
        case Qt.Key_Plus:
        case Qt.Key_Equal: player.setZoom(player.zoom * 1.25); break
        case Qt.Key_Minus: player.setZoom(player.zoom / 1.25); break
        case Qt.Key_Escape:
            if (transport.panel.length)
                transport.panel = ""
            else if (window.videoPip)
                window.leaveVideoPip()
            else if (window.visibility === Window.FullScreen)
                window.toggleFullScreen()
            else
                return false
            break
        default: return false
        }
        return true
    }
    function playFollowingVideo() {
        const id = session.currentId
        Qt.callLater(() => {
            if (id === session.currentId && video)
                navigate(gallery.nextVideoRow(session.currentRow), false)
        })
    }

    onVideoChanged: {
        if (!video && window.videoPip)
            window.leaveVideoPip()
        if (visible)
            showChrome()
    }
    onVisibleChanged: {
        if (visible) {
            showChrome()
            forceActiveFocus()
            Qt.callLater(strip.showCurrent)
        }
    }
    onWidthChanged: panGoal = clampPan(panGoal, zoomGoal)
    onHeightChanged: panGoal = clampPan(panGoal, zoomGoal)

    Connections {
        target: viewer.session
        function onSelectionChanged() {
            if (viewer.viewedId !== viewer.session.currentId) {
                transport.panel = ""
                viewer.playingMotion = false
                if (viewer.session.currentId.length === 0)
                    viewer.stopSlide()
                viewer.viewedId = viewer.session.currentId
                viewer.openPanel = ""
                viewer.pendingTurns = 0
                viewer.pendingEditorAngle = 0
                rotationMotion.reset()
                editorLoader.active = false
                edits.discard()
                viewer.turns = 0
                viewer.fit(true)
            }
            Qt.callLater(strip.showCurrent)
        }
        function onStateChanged() { viewer.finishNavigation() }
        function onMetadataChanged() {
            if (viewer.openPanel === "info")
                viewer.updateInformation()
        }
    }
    NumberAnimation {
        id: slideMotion
        target: viewer
        property: "slideProgress"
        from: 0
        to: 1
        duration: 185
        easing.type: Easing.OutCubic
        onFinished: viewer.stopSlide()
    }

    Keys.onPressed: event => {
        if (playingMotion && event.key === Qt.Key_Escape) {
            playingMotion = false
            event.accepted = true
            return
        }
        if (video && handleVideoKey(event)) {
            showChrome()
            event.accepted = true
            return
        }
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
            return
        if (toolMode.length > 0) {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
                if (event.key === Qt.Key_Escape && editorLoader.item.picker.length > 0)
                    editorLoader.item.picker = ""
                else
                    editorLoader.item.finishTool(false)
                event.accepted = true
            }
            return
        }
        switch (event.key) {
        case Qt.Key_Left: navigate(session.currentRow - 1, event.isAutoRepeat); break
        case Qt.Key_Right: navigate(session.currentRow + 1, event.isAutoRepeat); break
        case Qt.Key_Home: navigate(0, true); break
        case Qt.Key_End: navigate(gallery.count - 1, true); break
        case Qt.Key_0: if (ready) fit(); break
        case Qt.Key_1: if (ready) fill(); break
        case Qt.Key_Plus:
        case Qt.Key_Equal: if (ready) zoomTo(zoomGoal * 1.35); break
        case Qt.Key_Minus: if (ready) zoomTo(zoomGoal / 1.35); break
        case Qt.Key_R: rotate(event.modifiers & Qt.ShiftModifier ? -1 : 1); break
        case Qt.Key_Escape:
        case Qt.Key_Backspace:
            if (openPanel.length > 0)
                openPanel = ""
            else
                closeRequested()
            break
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            showChrome()
            return
        default: return
        }
        showChrome()
        event.accepted = true
    }
    Shortcut {
        sequences: [StandardKey.Copy]
        enabled: viewer.visible && viewer.ready && !edits.busy && viewer.toolMode.length === 0
        onActivated: viewer.copyPhoto()
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        enabled: viewer.visible && viewer.hasEdits && !edits.busy && viewer.toolMode.length === 0
        onActivated: editorLoader.item.save()
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: viewer.visible && viewer.editing && edits.canUndo && !edits.busy
        onActivated: edits.undo()
    }

    HoverHandler {
        property point last
        onHoveredChanged: if (!hovered) leaveDelay.restart()
        // Hover is also re-delivered when items under a resting pointer change,
        // so only real movement brings the chrome back.
        onPointChanged: {
            const now = point.position
            if (hovered && (now.x !== last.x || now.y !== last.y)) {
                last = now
                viewer.showChrome()
            }
        }
    }
    Timer {
        id: leaveDelay
        interval: viewer.video ? viewer.window.videoPip ? 1050 : 2400 : 600
        onTriggered: {
            if (viewer.openPanel.length === 0 && (!viewer.video || !transport.interacting))
                viewer.chromeShown = false
        }
    }

    Item {
        id: content
        anchors.fill: parent
        clip: true

        Rectangle {
            anchors.fill: parent
            color: Theme.backdrop
        }
        // A tiny blurred copy stretched over the window: soft colour behind
        // the margins. The software scene graph shows it without the blur.
        Image {
            id: ambient
            anchors.fill: parent
            visible: !frost.available
            source: viewer.session.thumbnail
            sourceSize: Qt.size(48, 48)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            opacity: Theme.light ? .75 : .45
        }
        MultiEffect {
            anchors.fill: parent
            visible: frost.available && ambient.status === Image.Ready
            source: ambient
            blurEnabled: true
            blur: 1.0
            blurMax: 48
            autoPaddingEnabled: false
            opacity: ambient.opacity
        }
        Image {
            anchors.fill: parent
            visible: viewer.session.state === ViewerSession.Loading && !viewer.waitingForSlide
            source: viewer.session.thumbnail
            sourceSize: Qt.size(384, 336)
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }
        FrameView { id: emptyFrame; visible: false }
        FrameView {
            id: outgoing
            visible: viewer.waitingForSlide || viewer.sliding
            opacity: 1 - viewer.slideProgress
            x: viewer.outgoingBounds.x - viewer.direction * 36 * viewer.slideProgress
            y: viewer.outgoingBounds.y
            width: viewer.outgoingBounds.width
            height: viewer.outgoingBounds.height
            rotation: viewer.outgoingAngle
        }
        FrameView {
            id: photoFrame
            objectName: "frameView"
            visible: viewer.ready
            opacity: viewer.hidePhoto ? 0 : viewer.sliding ? viewer.slideProgress : 1
            image: viewer.editing ? edits.image : animatedPhoto.visible ? emptyFrame.image : viewer.session.frame
            width: viewer.natural.width * viewer.pixelScale
            height: viewer.natural.height * viewer.pixelScale
            x: (viewer.width - width) / 2 + viewer.pan.x
               + (viewer.sliding ? viewer.direction * 36 * (1 - viewer.slideProgress) : 0)
            y: viewer.centreY - height / 2 + viewer.pan.y
            rotation: viewer.visibleAngle
            Accessible.role: Accessible.Graphic
            Accessible.name: viewer.session.title
            AnimatedImage {
                id: animatedPhoto
                objectName: "animatedPhoto"
                anchors.fill: parent
                source: viewer.ready && !viewer.editing ? viewer.session.animationUrl : ""
                sourceSize: viewer.session.frameSize
                visible: status === AnimatedImage.Ready && frameCount > 1
                playing: visible && viewer.visible
                cache: false
            }
        }
        Loader {
            id: videoLoader
            anchors.fill: parent
            active: viewer.video
            sourceComponent: VideoSurface {
                objectName: "videoSurface"
                source: viewer.playingMotion ? viewer.session.motionPath : viewer.session.videoPath
                onPlaybackEnded: {
                    if (viewer.playingMotion)
                        viewer.playingMotion = false
                    else
                        viewer.playFollowingVideo()
                }
            }
        }
    }

    MouseArea {
        parent: content
        anchors.fill: parent
        property point grabbed
        property point from
        cursorShape: viewer.zoom > 1 ? (pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
        onPressed: mouse => {
            viewer.forceActiveFocus()
            if (viewer.video) {
                transport.panel = ""
                viewer.showChrome()
                if (viewer.window.videoPip)
                    viewer.window.startSystemMove()
            }
            if (viewer.toolMode.length === 0)
                viewer.openPanel = ""
            grabbed = Qt.point(mouse.x, mouse.y)
            from = viewer.panGoal
        }
        onPositionChanged: mouse => {
            if (pressed)
                viewer.panGoal = viewer.clampPan(Qt.point(from.x + mouse.x - grabbed.x, from.y + mouse.y - grabbed.y),
                                                viewer.zoomGoal)
        }
        onDoubleClicked: {
            if (viewer.video)
                viewer.window.toggleFullScreen()
            else if (viewer.ready && viewer.toolMode.length === 0)
                viewer.toggleFill()
        }
        onWheel: wheel => {
            const delta = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y * 3 : wheel.angleDelta.y
            if (viewer.video && viewer.player) {
                viewer.player.setZoom(viewer.player.zoom * Math.pow(1.25, delta / 120))
                viewer.showChrome()
            } else if (viewer.ready) {
                viewer.zoomTo(viewer.zoomGoal * Math.pow(1.2, delta / 120), Qt.point(wheel.x, wheel.y))
            }
        }
    }

    FrostBackdrop {
        id: frost
        objectName: "viewerFrost"
        anchors.fill: parent
        content: content
        active: viewer.visible && (chrome.visible || subtitles.visible || viewer.failed)
    }

    VideoCaptions {
        id: subtitles
        objectName: "videoCaptions"
        frost: viewer.editorFrost
        cue: viewer.player?.subtitle ?? ""
        bottomMargin: viewer.chromeShown ? viewer.window.videoPip ? 86 : 162 : 42
        compact: viewer.window.videoPip
    }

    Item {
        id: chrome
        objectName: "viewerChrome"
        anchors.fill: parent
        opacity: viewer.chromeShown || viewer.toolMode.length > 0 ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }

        Item {
            objectName: "viewerNormalChrome"
            anchors.fill: parent
            opacity: viewer.toolMode.length === 0 ? 1 : 0
            visible: opacity > .003
            enabled: viewer.toolMode.length === 0
            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

            MouseArea {
                width: parent.width
                height: viewer.window.videoPip ? 35 : 72
                onPressed: viewer.window.startSystemMove()
                onDoubleClicked: windowActions.toggleMaximized()
            }

            Text {
                id: title
                objectName: "photoTitle"
                visible: !viewer.window.videoPip
                y: 15
                x: 150
                width: parent.width - 300
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                text: viewer.session.title
                color: "#ffffff"
                style: Text.Outline
                styleColor: "#b0000000"
                font.family: Theme.uiFont
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            Text {
                y: 40
                x: title.x
                width: title.width
                horizontalAlignment: Text.AlignHCenter
                visible: !viewer.window.videoPip && (viewer.ready || (viewer.player?.videoSize.width ?? 0) > 0)
                text: viewer.video ? ("%1 × %2").arg(viewer.player?.videoSize.width ?? 0).arg(viewer.player?.videoSize.height ?? 0)
                      : ("%1 × %2   •   %3%").arg(viewer.natural.width).arg(viewer.natural.height)
                          .arg(Math.round(viewer.pixelScale * Screen.devicePixelRatio * 100))
                color: "#eeffffff"
                style: Text.Outline
                styleColor: title.styleColor
                font.family: Theme.uiFont
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }

            GlassPanel {
                objectName: "backPanel"
                visible: !viewer.window.videoPip
                frost: frost
                x: 14
                y: 14
                width: 44
                height: 44
                IconButton {
                    anchors.centerIn: parent
                    text: Theme.tr("Back", "Назад")
                    glyph: "back"
                    onClicked: viewer.closeRequested()
                }
            }

            WindowActions {
                id: windowActions
                visible: !viewer.window.videoPip
                frost: frost
                window: viewer.window
                x: viewer.width - width - 14
                y: 14
            }

            GlassPanel {
                objectName: "previousPanel"
                visible: !viewer.window.videoPip
                frost: frost
                x: 14
                y: Math.round((viewer.height - height) / 2)
                width: 44
                height: 44
                IconButton {
                    anchors.centerIn: parent
                    text: Theme.tr("Previous photo", "Предыдущее фото")
                    glyph: "back"
                    enabled: viewer.session.currentRow > 0
                    onClicked: viewer.navigate(viewer.session.currentRow - 1, false)
                }
            }
            GlassPanel {
                objectName: "nextPanel"
                visible: !viewer.window.videoPip
                frost: frost
                x: viewer.width - width - 14
                y: Math.round((viewer.height - height) / 2)
                width: 44
                height: 44
                IconButton {
                    anchors.centerIn: parent
                    text: Theme.tr("Next photo", "Следующее фото")
                    glyph: "chevron"
                    enabled: viewer.session.currentRow >= 0 && viewer.session.currentRow < viewer.gallery.count - 1
                    onClicked: viewer.navigate(viewer.session.currentRow + 1, false)
                }
            }

            GlassPanel {
                visible: viewer.window.canPlayVideo && viewer.ready && !viewer.editing
                         && viewer.session.motionPath.length > 0
                frost: frost
                x: viewer.width - width - 14
                y: 70
                width: motionLabel.advanceWidth + 28
                height: 44
                LabelButton {
                    id: motionButton
                    anchors.fill: parent
                    text: Theme.tr("Play motion photo", "Воспроизвести живое фото")
                    TextMetrics {
                        id: motionLabel
                        text: motionButton.text
                        font.family: Theme.uiFont
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }
                    onClicked: viewer.playingMotion = true
                }
            }

            GlassPanel {
                objectName: "zoomPanel"
                frost: frost
                visible: viewer.wide && !viewer.video
                x: 14
                y: dock.y
                width: 236
                height: 44

                IconButton {
                    x: 6
                    y: 2
                    width: 36
                    text: Theme.tr("Zoom out", "Уменьшить")
                    glyph: "minus"
                    onClicked: viewer.zoomTo(viewer.zoomGoal / 1.35)
                }
                AccentSlider {
                    x: 44
                    y: 4
                    width: 148
                    height: 36
                    Accessible.name: Theme.tr("Zoom", "Масштаб")
                    value: Math.log(viewer.zoomGoal / viewer.minZoom) / Math.log(viewer.maxZoom / viewer.minZoom)
                    onMoved: viewer.zoomTo(viewer.minZoom * Math.pow(viewer.maxZoom / viewer.minZoom, value))
                }
                IconButton {
                    x: 194
                    y: 2
                    width: 36
                    text: Theme.tr("Zoom in", "Увеличить")
                    glyph: "plus"
                    onClicked: viewer.zoomTo(viewer.zoomGoal * 1.35)
                }
            }

            GlassPanel {
                id: dock
                objectName: "actionDock"
                frost: frost
                x: Math.round((viewer.width - width) / 2)
                y: filmstrip.y - height - 12
                width: 252
                height: 44
                visible: !viewer.video

                Row {
                    anchors.centerIn: parent
                    IconButton {
                        objectName: "informationButton"
                        text: Theme.tr("Information", "Информация")
                        glyph: "info"
                        enabled: viewer.ready
                        selected: viewer.openPanel === "info"
                        onClicked: viewer.toggleInformation()
                    }
                    IconButton {
                        objectName: "copyButton"
                        text: Theme.tr("Copy photo", "Копировать фото")
                        glyph: "copy"
                        enabled: viewer.ready && !edits.busy
                        onClicked: viewer.copyPhoto()
                    }
                    IconButton {
                        objectName: "favouriteButton"
                        text: viewer.session.favourite ? Theme.tr("Remove from favourites", "Убрать из избранного")
                                                         : Theme.tr("Add to favourites", "Добавить в избранное")
                        glyph: "heart"
                        enabled: viewer.ready
                        selected: viewer.session.favourite
                        onClicked: viewer.session.toggleFavourite()
                    }
                    IconButton {
                        text: Theme.tr("Rotate", "Повернуть")
                        glyph: "rotate"
                        enabled: viewer.ready
                        onClicked: viewer.rotate(1)
                    }
                    IconButton {
                        text: viewer.fitted ? Theme.tr("Fill window", "Заполнить окно")
                                            : Theme.tr("Fit entire photo", "Вместить фото целиком")
                        glyph: viewer.fitted ? "expand" : "compress"
                        enabled: viewer.ready
                        onClicked: viewer.toggleFill()
                    }
                    IconButton {
                        text: Theme.tr("More actions", "Другие действия")
                        glyph: "dots"
                        selected: viewer.openPanel === "more"
                        onClicked: viewer.openPanel = selected ? "" : "more"
                    }
                }
            }

            VideoTransport {
                id: transport
                objectName: "videoTransport"
                anchors.fill: parent
                visible: viewer.video
                player: viewer.player
                window: viewer.window
                frost: viewer.editorFrost
                onActivity: if (viewer.video) viewer.showChrome()
                onNotice: message => viewer.notify(message)
            }

            GlassPanel {
                objectName: "editPanel"
                frost: frost
                visible: !viewer.video
                x: viewer.width - width - 14
                y: dock.y
                width: 100
                height: 44
                LabelButton {
                    objectName: "editButton"
                    anchors.fill: parent
                    anchors.margins: 4
                    text: "Edit"
                    selected: viewer.openPanel === "edit"
                    enabled: viewer.ready
                    onClicked: viewer.startEditing()
                }
            }

            GlassPanel {
                id: filmstrip
                objectName: "filmstrip"
                visible: !viewer.video
                frost: frost
                x: Math.round((viewer.width - width) / 2)
                y: viewer.height - height - 14
                width: Math.min(818, viewer.width - 28)
                height: 92

                ListView {
                    id: strip
                    objectName: "filmstripList"
                    anchors.fill: parent
                    anchors.margins: 10
                    orientation: ListView.Horizontal
                    spacing: 6
                    clip: true
                    reuseItems: true
                    boundsBehavior: Flickable.StopAtBounds
                    // No thumbnails are requested while the viewer is closed.
                    model: viewer.visible && !viewer.video ? viewer.gallery : null

                    highlightRangeMode: ListView.ApplyRange
                    preferredHighlightBegin: (width - 118) / 2
                    preferredHighlightEnd: (width + 118) / 2
                    highlightMoveDuration: 0
                    highlightResizeDuration: 0

                    NumberAnimation {
                        id: stripMotion
                        target: strip
                        property: "contentX"
                        duration: 185
                        easing.type: Easing.OutCubic
                    }
                    onMovementStarted: stripMotion.stop()

                    function showCurrent() {
                        const row = viewer.session.currentRow
                        if (row < 0 || row >= count)
                            return
                        stripMotion.stop()
                        const start = contentX
                        const smooth = viewer.smoothStrip && Math.abs(currentIndex - row) === 1 && !moving
                        viewer.smoothStrip = false
                        currentIndex = row
                        forceLayout()
                        positionViewAtIndex(row, ListView.Center)
                        const end = contentX
                        if (smooth && Math.abs(start - end) > 1) {
                            contentX = start
                            stripMotion.from = start
                            stripMotion.to = end
                            stripMotion.start()
                        }
                    }
                    onCountChanged: Qt.callLater(showCurrent)
                    onWidthChanged: Qt.callLater(showCurrent)

                    delegate: Item {
                        id: slide
                        required property string assetId
                        required property string name
                        required property url thumbnail
                        readonly property bool current: assetId === viewer.session.currentId
                        width: current ? 118 : 34
                        height: 72
                        Accessible.role: Accessible.ListItem
                        Accessible.name: name

                        RoundedImage {
                            id: preview
                            anchors.fill: parent
                            radius: 8
                            source: slide.thumbnail
                            sourceSize: Qt.size(192, 168)
                        }
                        Icon {
                            anchors.centerIn: parent
                            name: "play"
                            visible: preview.missingVideoCover
                        }
                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: "transparent"
                            border.width: slide.current ? 2 : 0
                            border.color: "#f2ffffff"
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: viewer.navigate(viewer.gallery.rowOf(slide.assetId), false)
                        }
                    }
                }
            }

            Popover {
                objectName: "informationPanel"
                z: 2
                frost: frost
                open: viewer.openPanel === "info"
                x: Math.round((viewer.width - width) / 2)
                y: dock.y - height - 10
                width: Math.min(Math.max(detailsGrid.implicitWidth, copyPath.implicitWidth) + padding * 2,
                                450, viewer.width - 28)
                height: detailsColumn.implicitHeight + padding * 2
                padding: 14
                onDismissed: viewer.openPanel = ""
                Column {
                    id: detailsColumn
                    width: parent.width
                    spacing: 6
                    GridLayout {
                        id: detailsGrid
                        width: parent.width
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 6
                        Repeater {
                            model: viewer.detailRows.length * 2
                            Text {
                                required property int index
                                Layout.fillWidth: index % 2 === 1
                                Layout.minimumWidth: index % 2 === 1 ? 0 : implicitWidth
                                text: index % 2 === 0 ? viewer.detailRows[index >> 1].label : viewer.detailRows[index >> 1].value
                                textFormat: Text.PlainText
                                elide: Text.ElideMiddle
                                color: index % 2 === 0 ? Theme.dim : Theme.text
                                font.family: Theme.uiFont
                                font.pixelSize: 13
                            }
                        }
                    }
                    LabelButton {
                        id: copyPath
                        implicitWidth: visible ? copyPathText.advanceWidth + 24 : 0
                        width: implicitWidth
                        visible: viewer.session.filePath.length > 0
                        text: Theme.tr("Copy file path", "Копировать путь")
                        TextMetrics { id: copyPathText; text: copyPath.text; font.family: Theme.uiFont; font.pixelSize: 12; font.weight: Font.DemiBold }
                        onClicked: { edits.copyText(viewer.session.filePath); viewer.notify(Theme.tr("Path copied", "Путь скопирован")) }
                    }
                }
            }
            Popover {
                z: 2
                frost: frost
                open: viewer.openPanel === "more"
                x: dock.x + dock.width - width
                y: dock.y - height - 10
                width: 216
                height: moreCommands.implicitHeight + padding * 2
                onDismissed: viewer.openPanel = ""
                Column {
                    id: moreCommands
                    width: parent.width
                    spacing: 4
                    LabelButton {
                        width: parent.width
                        visible: viewer.hasEdits
                        enabled: !edits.busy
                        text: Theme.tr("Save copy…", "Сохранить копию…")
                        onClicked: { viewer.openPanel = ""; editorLoader.item.save() }
                    }
                    LabelButton {
                        width: parent.width
                        text: viewer.window.visibility === Window.FullScreen
                              ? Theme.tr("Exit full screen", "Выйти из полноэкранного режима")
                              : Theme.tr("Full screen", "Во весь экран")
                        onClicked: { viewer.openPanel = ""; viewer.window.toggleFullScreen() }
                    }
                }
            }
        }
    }

    PhotoEdits {
        id: edits
        objectName: "photoEdits"
        onCopied: success => viewer.notify(success ? Theme.tr("Photo copied", "Фото скопировано")
                                                   : Theme.tr("Couldn't copy photo", "Не удалось скопировать фото"))
        onSaved: success => viewer.notify(success ? Theme.tr("Copy saved", "Копия сохранена")
                                                  : Theme.tr("Couldn't save copy", "Не удалось сохранить копию"))
    }
    Loader {
        id: editorLoader
        objectName: "photoEditorLoader"
        anchors.fill: parent
        z: 3
        active: false
        sourceComponent: PhotoEditor {
            frost: editorFrost
            edits: editDocument
            photoLayer: content
            chrome: viewerChrome
            photo: viewer.photoBounds
            dockTop: dock.y
            open: viewer.openPanel === "edit"
            onRefitRequested: viewer.fit(true)
            onZoomRequested: (delta, anchor) => viewer.zoomTo(viewer.zoomGoal * Math.pow(1.2, delta / 120), anchor)
            onAngleRequested: (angle, animated) => animated ? rotationMotion.animate(angle) : rotationMotion.track(angle)
            onRotationFinished: (angle, accepted) => viewer.finishEditorRotation(angle, accepted)
        }
    }
    readonly property PhotoEdits editDocument: edits
    readonly property Item viewerChrome: chrome
    readonly property FrostBackdrop editorFrost: frost
    Timer { id: noticeTimer; interval: 2200; onTriggered: viewer.notification = "" }
    GlassPanel {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 58
        z: 4
        width: notice.implicitWidth + 26
        height: 34
        radius: 17
        interactive: false
        opacity: viewer.notification.length > 0 && viewer.toolMode.length === 0 ? 1 : 0
        visible: opacity > .003
        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Text {
            id: notice
            anchors.centerIn: parent
            text: viewer.notification
            color: Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 13
        }
    }

    Timer {
        id: patience
        interval: 250
        running: viewer.session.state === ViewerSession.Loading
    }
    GlassPanel {
        objectName: "loadingPanel"
        frost: frost
        visible: !patience.running && (viewer.session.state === ViewerSession.Loading
                 || (viewer.player?.playingVideo === false && !viewer.failed))
        x: Math.round((viewer.width - width) / 2)
        y: Math.round((viewer.height - height) / 2)
        width: 130
        height: 44
        Text {
            anchors.centerIn: parent
            text: Theme.tr("Opening…", "Открытие…")
            color: Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
    }

    GlassPanel {
        objectName: "errorPanel"
        frost: frost
        visible: viewer.failed
        x: Math.round((viewer.width - width) / 2)
        y: Math.round((viewer.height - height) / 2)
        width: Math.min(400, viewer.width - 40)
        height: 128
        radius: 24

        Text {
            x: 20
            y: 22
            width: parent.width - 40
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            text: viewer.player?.errorText || viewer.session.errorText
            color: Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 76
            spacing: 8
            LabelButton {
                width: 120
                text: Theme.tr("Try again", "Повторить")
                selected: true
                onClicked: viewer.video ? viewer.player?.retry() : viewer.session.retry()
            }
            LabelButton {
                width: 120
                text: Theme.tr("Back", "Назад")
                onClicked: viewer.closeRequested()
            }
        }
    }
}
