import QtQuick
import QtQuick.Controls
import QtCore
import VetroLook.Shell

Window {
    id: preview
    required property bool fromExplorer
    property ViewerSession session: null
    property string fileName: ""
    property bool emptyArchive: false
    property int entryCount: 0
    readonly property bool archive: entryCount > 1
    readonly property bool hasVideo: (session?.videoPath.length ?? 0) > 0
    readonly property var player: video.item
    readonly property string error: emptyArchive ? Theme.tr("This archive has no readable images.", "В архиве нет читаемых изображений.")
        : (player?.errorText || session?.errorText || "")
    objectName: "quickLookWindow"
    title: Theme.tr("Quick Look", "Быстрый просмотр") + " — " + fileName
    flags: fromExplorer ? Qt.Tool | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus : Qt.Window
    visible: false
    color: Theme.window
    onClosing: close => {
        close.accepted = false
        quickLookControl.dismiss()
    }

    Settings {
        id: preferences
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/vetrolook.ini"
        category: "Library"
        property string theme: ""
        property string language: ""
    }
    onVisibleChanged: {
        if (visible) {
            preferences.sync()
            Theme.light = preferences.theme === "light"
            if (preferences.language.length > 0)
                Theme.russian = preferences.language === "ru"
        }
    }

    Shortcut { sequence: "Escape"; onActivated: quickLookControl.dismiss() }
    Shortcut { sequence: "Space"; onActivated: quickLookControl.dismiss() }
    Shortcut { sequence: "Return"; onActivated: quickLookControl.openInViewer() }
    Shortcut { sequence: "Left"; enabled: preview.archive; onActivated: preview.session.step(-1) }
    Shortcut { sequence: "Right"; enabled: preview.archive; onActivated: preview.session.step(1) }

    GlassPanel {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 12
        height: 50
        radius: 18

        Text {
            anchors.left: parent.left
            anchors.right: openFull.left
            anchors.leftMargin: 16
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: preview.fileName
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 15
            font.weight: Font.DemiBold
        }
        LabelButton {
            id: openFull
            objectName: "openQuickLookFile"
            anchors.right: closePreview.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(header.width / 2, openLabel.advanceWidth + 24)
            text: Theme.tr("Open in Vetro Look", "Открыть в Vetro Look")
            onClicked: quickLookControl.openInViewer()
            TextMetrics {
                id: openLabel
                text: openFull.text
                font.family: Theme.uiFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }
        IconButton {
            id: closePreview
            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            glyph: "close"
            text: Theme.tr("Close preview", "Закрыть предпросмотр")
            onClicked: quickLookControl.dismiss()
        }
    }

    Item {
        id: media
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: controls.visible ? controls.top : parent.bottom
        anchors.margins: 12
        clip: true

        FrameView { id: emptyFrame; visible: false }
        FrameView {
            anchors.centerIn: parent
            readonly property size frameSize: preview.session?.frameSize ?? Qt.size(0, 0)
            readonly property real aspect: frameSize.height > 0 ? frameSize.width / frameSize.height : 1
            width: Math.min(media.width, media.height * aspect)
            height: width / aspect
            visible: !preview.hasVideo && preview.session?.state === ViewerSession.Ready
            image: visible && !animation.visible ? preview.session.frame : emptyFrame.image
            AnimatedImage {
                id: animation
                anchors.fill: parent
                source: parent.visible ? preview.session.animationUrl : ""
                sourceSize: parent.frameSize
                visible: status === AnimatedImage.Ready && frameCount > 1
                playing: visible && preview.visible
                cache: false
            }
        }
        Loader {
            id: video
            anchors.fill: parent
            active: preview.hasVideo
            sourceComponent: VideoSurface {
                objectName: "quickLookVideo"
                rememberPosition: false
                source: preview.session?.videoPath ?? ""
            }
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: preview.visible && preview.error.length === 0 &&
                     (preview.hasVideo ? !(preview.player?.playingVideo ?? false)
                      : preview.session?.state !== ViewerSession.Ready)
        }
        Text {
            anchors.centerIn: parent
            width: parent.width - 32
            visible: preview.error.length > 0
            text: preview.error
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 14
        }
    }

    GlassPanel {
        id: controls
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        height: 46
        radius: 18
        visible: preview.hasVideo || preview.archive

        IconButton {
            id: play
            anchors.left: parent.left
            anchors.leftMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            visible: preview.hasVideo
            glyph: preview.player?.paused ? "play" : "pause"
            text: preview.player?.paused ? Theme.tr("Play", "Воспроизвести") : Theme.tr("Pause", "Пауза")
            enabled: preview.player?.playingVideo ?? false
            onClicked: preview.player.togglePlayback()
        }
        Slider {
            anchors.left: play.right
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: preview.hasVideo
            enabled: preview.player?.seekable ?? false
            to: Math.max(1, preview.player?.duration ?? 0)
            value: preview.player?.position ?? 0
            palette.highlight: Theme.accent
            Accessible.name: Theme.tr("Video position", "Позиция видео")
            onMoved: preview.player.seek(value)
        }
        Row {
            anchors.centerIn: parent
            spacing: 6
            visible: preview.archive
            IconButton {
                glyph: "back"
                text: Theme.tr("Previous image", "Предыдущее изображение")
                enabled: (preview.session?.currentRow ?? -1) > 0
                onClicked: preview.session.step(-1)
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: ((preview.session?.currentRow ?? -1) + 1) + " / " + preview.entryCount
                color: Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 13
            }
            IconButton {
                glyph: "chevron"
                text: Theme.tr("Next image", "Следующее изображение")
                enabled: (preview.session?.currentRow ?? 0) + 1 < preview.entryCount
                onClicked: preview.session.step(1)
            }
        }
    }
}
