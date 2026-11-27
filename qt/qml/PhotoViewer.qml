import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import VetroLook.Shell

// The photo under floating glass. Geometry follows docs/assets/viewer.webp.
FocusScope {
    id: viewer
    required property Window window
    required property ViewerSession session
    required property GalleryModel gallery

    property real zoom: 1  // Relative to "fit the window".
    property int turns: 0  // Quarter turns, clockwise.
    property point pan: Qt.point(0, 0)
    property bool chromeShown: true

    readonly property bool ready: session.state === ViewerSession.Ready
    readonly property bool failed: session.state === ViewerSession.Failed
    readonly property size natural: session.frameSize
    readonly property bool sideways: turns % 2 !== 0
    readonly property real shownWidth: sideways ? natural.height : natural.width
    readonly property real shownHeight: sideways ? natural.width : natural.height
    readonly property real fitScale: shownWidth > 0 && shownHeight > 0
        ? Math.min(width / shownWidth, height / shownHeight) : 1
    readonly property real pixelScale: fitScale * zoom
    readonly property real minZoom: Math.min(1, .1 / fitScale)
    readonly property real maxZoom: Math.max(1, 16 / fitScale)
    readonly property bool wide: width >= 1100

    function clampPan(point) {
        const x = Math.max(0, (shownWidth * pixelScale - width) / 2)
        const y = Math.max(0, (shownHeight * pixelScale - height) / 2)
        return Qt.point(Math.max(-x, Math.min(x, point.x)), Math.max(-y, Math.min(y, point.y)))
    }
    // Zooms while keeping the picture point under `anchor` still.
    function zoomTo(value, anchor) {
        const next = Math.max(minZoom, Math.min(maxZoom, value))
        const factor = next / zoom
        const centre = Qt.point(width / 2, height / 2)
        const from = anchor === undefined ? centre : anchor
        const moved = Qt.point(from.x - centre.x - (from.x - centre.x - pan.x) * factor,
                               from.y - centre.y - (from.y - centre.y - pan.y) * factor)
        zoom = next
        pan = clampPan(moved)
    }
    function fit() {
        zoom = 1
        pan = Qt.point(0, 0)
    }
    function actualSize() {
        zoomTo(1 / (fitScale * Screen.devicePixelRatio))
    }
    function rotate(step) {
        turns = (turns + step + 4) % 4
        fit()
    }
    function showChrome() {
        leaveDelay.stop()
        chromeShown = true
    }

    onVisibleChanged: {
        if (visible) {
            showChrome()
            forceActiveFocus()
        }
    }
    onWidthChanged: pan = clampPan(pan)
    onHeightChanged: pan = clampPan(pan)

    Connections {
        target: viewer.session
        function onSelectionChanged() {
            viewer.turns = 0
            viewer.fit()
            Qt.callLater(strip.showCurrent)
        }
    }

    Keys.onPressed: event => {
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
            return
        switch (event.key) {
        case Qt.Key_Left: session.step(-1); break
        case Qt.Key_Right: session.step(1); break
        case Qt.Key_Home: session.openRow(0); break
        case Qt.Key_End: session.openRow(gallery.count - 1); break
        case Qt.Key_0: fit(); break
        case Qt.Key_1: actualSize(); break
        case Qt.Key_Plus:
        case Qt.Key_Equal: zoomTo(zoom * 1.35); break
        case Qt.Key_Minus: zoomTo(zoom / 1.35); break
        case Qt.Key_R: rotate(event.modifiers & Qt.ShiftModifier ? -1 : 1); break
        case Qt.Key_Escape:
        case Qt.Key_Backspace: session.close(); break
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            showChrome()
            return
        default: return
        }
        showChrome()
        event.accepted = true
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
        interval: 600
        onTriggered: viewer.chromeShown = false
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
            visible: viewer.session.state === ViewerSession.Loading
            source: viewer.session.thumbnail
            sourceSize: Qt.size(384, 336)
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }
        FrameView {
            objectName: "frameView"
            visible: viewer.ready
            image: viewer.session.frame
            width: viewer.natural.width * viewer.pixelScale
            height: viewer.natural.height * viewer.pixelScale
            x: (viewer.width - width) / 2 + viewer.pan.x
            y: (viewer.height - height) / 2 + viewer.pan.y
            rotation: viewer.turns * 90
            Accessible.role: Accessible.Graphic
            Accessible.name: viewer.session.title
        }
    }

    MouseArea {
        anchors.fill: parent
        property point grabbed
        property point from
        cursorShape: viewer.zoom > 1 ? (pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
        onPressed: mouse => {
            viewer.forceActiveFocus()
            grabbed = Qt.point(mouse.x, mouse.y)
            from = viewer.pan
        }
        onPositionChanged: mouse => {
            if (pressed)
                viewer.pan = viewer.clampPan(Qt.point(from.x + mouse.x - grabbed.x, from.y + mouse.y - grabbed.y))
        }
        onDoubleClicked: viewer.zoom === 1 ? viewer.actualSize() : viewer.fit()
        onWheel: wheel => viewer.zoomTo(viewer.zoom * Math.pow(1.2, wheel.angleDelta.y / 120), Qt.point(wheel.x, wheel.y))
    }

    FrostBackdrop {
        id: frost
        objectName: "viewerFrost"
        anchors.fill: parent
        content: content
        active: viewer.visible && (chrome.visible || viewer.failed)
    }

    Item {
        id: chrome
        objectName: "viewerChrome"
        anchors.fill: parent
        opacity: viewer.chromeShown ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }

        MouseArea {
            width: parent.width
            height: 72
            onPressed: viewer.window.startSystemMove()
            onDoubleClicked: windowActions.toggleMaximized()
        }

        Text {
            id: title
            objectName: "photoTitle"
            y: 15
            x: 150
            width: parent.width - 300
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            text: viewer.session.title
            color: Theme.text
            style: Text.Raised
            styleColor: Theme.light ? "#80ffffff" : "#80000000"
            font.family: Theme.uiFont
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }
        Text {
            y: 40
            x: title.x
            width: title.width
            horizontalAlignment: Text.AlignHCenter
            visible: viewer.ready
            text: qsTr("%1 × %2   •   %3%").arg(viewer.natural.width).arg(viewer.natural.height)
                      .arg(Math.round(viewer.pixelScale * Screen.devicePixelRatio * 100))
            color: Theme.dim
            style: Text.Raised
            styleColor: title.styleColor
            font.family: Theme.uiFont
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }

        GlassPanel {
            objectName: "backPanel"
            frost: frost
            x: 14
            y: 14
            width: 44
            height: 44
            IconButton {
                anchors.centerIn: parent
                text: qsTr("Back")
                glyph: "back"
                onClicked: viewer.session.close()
            }
        }

        WindowActions {
            id: windowActions
            frost: frost
            window: viewer.window
            x: viewer.width - width - 14
            y: 14
        }

        GlassPanel {
            objectName: "previousPanel"
            frost: frost
            x: 14
            y: Math.round((viewer.height - height) / 2)
            width: 44
            height: 44
            IconButton {
                anchors.centerIn: parent
                text: qsTr("Previous photo")
                glyph: "back"
                enabled: viewer.session.currentRow > 0
                onClicked: viewer.session.step(-1)
            }
        }
        GlassPanel {
            objectName: "nextPanel"
            frost: frost
            x: viewer.width - width - 14
            y: Math.round((viewer.height - height) / 2)
            width: 44
            height: 44
            IconButton {
                anchors.centerIn: parent
                text: qsTr("Next photo")
                glyph: "chevron"
                enabled: viewer.session.currentRow >= 0 && viewer.session.currentRow < viewer.gallery.count - 1
                onClicked: viewer.session.step(1)
            }
        }

        GlassPanel {
            objectName: "zoomPanel"
            frost: frost
            visible: viewer.wide
            x: 14
            y: dock.y
            width: 236
            height: 44

            IconButton {
                x: 6
                y: 2
                width: 36
                text: qsTr("Zoom out")
                glyph: "minus"
                onClicked: viewer.zoomTo(viewer.zoom / 1.35)
            }
            Slider {
                id: zoomSlider
                x: 44
                y: 4
                width: 148
                height: 36
                focusPolicy: Qt.TabFocus
                Accessible.name: qsTr("Zoom")
                value: Math.log(viewer.zoom / viewer.minZoom) / Math.log(viewer.maxZoom / viewer.minZoom)
                onMoved: viewer.zoomTo(viewer.minZoom * Math.pow(viewer.maxZoom / viewer.minZoom, value))
                background: Rectangle {
                    x: zoomSlider.leftPadding
                    y: (zoomSlider.height - height) / 2
                    width: zoomSlider.availableWidth
                    height: 4
                    radius: 2
                    color: Theme.track
                    Rectangle {
                        width: zoomSlider.visualPosition * parent.width
                        height: parent.height
                        radius: 2
                        color: Theme.accent
                    }
                }
                handle: Rectangle {
                    x: zoomSlider.leftPadding + zoomSlider.visualPosition * (zoomSlider.availableWidth - width)
                    y: (zoomSlider.height - height) / 2
                    width: 14
                    height: 14
                    radius: 7
                    color: Theme.thumb
                    border.width: zoomSlider.visualFocus ? 2 : 0
                    border.color: Theme.text
                }
            }
            IconButton {
                x: 194
                y: 2
                width: 36
                text: qsTr("Zoom in")
                glyph: "plus"
                onClicked: viewer.zoomTo(viewer.zoom * 1.35)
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

            Row {
                anchors.centerIn: parent
                IconButton { text: qsTr("Information"); glyph: "info"; enabled: false }
                IconButton { text: qsTr("Copy"); glyph: "copy"; enabled: false }
                IconButton { text: qsTr("Favourite"); glyph: "heart"; enabled: false }
                IconButton {
                    text: qsTr("Rotate")
                    glyph: "rotate"
                    enabled: viewer.ready
                    onClicked: viewer.rotate(1)
                }
                IconButton {
                    text: viewer.zoom === 1 ? qsTr("Actual size") : qsTr("Fit")
                    glyph: viewer.zoom === 1 ? "expand" : "compress"
                    enabled: viewer.ready
                    onClicked: viewer.zoom === 1 ? viewer.actualSize() : viewer.fit()
                }
                IconButton { text: qsTr("More actions"); glyph: "dots"; enabled: false }
            }
        }

        GlassPanel {
            objectName: "editPanel"
            frost: frost
            x: viewer.width - width - 14
            y: dock.y
            width: 100
            height: 44
            LabelButton {
                anchors.fill: parent
                anchors.margins: 4
                text: qsTr("Edit")
                enabled: false
            }
        }

        GlassPanel {
            id: filmstrip
            objectName: "filmstrip"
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
                model: viewer.visible ? viewer.gallery : null

                // The open slide is wider than the rest, so let the view track
                // it as its current item rather than computing a position.
                highlightRangeMode: ListView.ApplyRange
                preferredHighlightBegin: (width - 118) / 2
                preferredHighlightEnd: (width + 118) / 2
                highlightMoveDuration: 0
                highlightResizeDuration: 0

                function showCurrent() {
                    const row = viewer.session.currentRow
                    if (row < 0 || row >= count)
                        return
                    currentIndex = row
                    forceLayout()
                    positionViewAtIndex(row, ListView.Center)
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
                        anchors.fill: parent
                        radius: 8
                        source: slide.thumbnail
                        sourceSize: Qt.size(192, 168)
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
                        onClicked: viewer.session.open(slide.assetId)
                    }
                }
            }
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
        visible: viewer.session.state === ViewerSession.Loading && !patience.running
        x: Math.round((viewer.width - width) / 2)
        y: Math.round((viewer.height - height) / 2)
        width: 130
        height: 44
        Text {
            anchors.centerIn: parent
            text: qsTr("Opening…")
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
            text: viewer.session.errorText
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
                text: qsTr("Try again")
                selected: true
                onClicked: viewer.session.retry()
            }
            LabelButton {
                width: 120
                text: qsTr("Back")
                onClicked: viewer.session.close()
            }
        }
    }
}
