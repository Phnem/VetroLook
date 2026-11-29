import QtQuick
import QtQuick.Controls
import VetroLook.Shell

Item {
    id: transport
    required property var player
    required property Window window
    required property FrostBackdrop frost
    property string panel: ""
    property var trackChoices: []
    property bool videoReady: player?.playingVideo ?? false
    property int seekStep: 10
    readonly property bool pip: window.videoPip
    readonly property bool interacting: dockHover.hovered || timeline.pressed || panel.length > 0
    readonly property color ink: Theme.light ? "#24211c" : "#fff8ed"
    readonly property real duration: player?.duration ?? 0
    readonly property int speedPercent: Math.round((player?.speed ?? 1) * 100)
    signal activity()
    signal notice(string message)

    function clock(seconds) {
        const whole = Math.max(0, Math.floor(seconds))
        const hours = Math.floor(whole / 3600)
        const minutes = Math.floor((whole % 3600) / 60)
        return (hours ? hours + ":" + String(minutes).padStart(2, "0") : minutes)
             + ":" + String(whole % 60).padStart(2, "0")
    }
    function formatSpeed(percent) {
        const digits = String(percent / 100)
        return (Theme.russian ? digits.replace(".", ",") : digits) + "×"
    }
    function togglePanel(next) {
        panel = panel === next ? "" : next
        if (panel === "audio" || panel === "sub")
            trackChoices = player.tracks(panel === "sub")
        activity()
    }
    function changeTrack(id) {
        const subtitles = panel === "sub"
        player.selectTrack(subtitles, id)
        trackChoices = player.tracks(subtitles)
    }
    function captureFrame() {
        const path = player.saveFrame()
        notice(path.length ? Theme.tr("Frame saved to Pictures", "Кадр сохранён в «Изображения»")
                           : Theme.tr("Couldn't save the frame", "Не удалось сохранить кадр"))
    }
    function showLoop() {
        player.toggleLoop()
        notice(player.loopEnd >= 0 ? Theme.tr("A–B loop on", "Повтор A–B включён")
             : player.loopStart >= 0 ? Theme.tr("Loop start set", "Начало повтора отмечено")
             : Theme.tr("A–B loop cleared", "Повтор A–B снят"))
    }
    function delay(subtitles, delta) {
        player.adjustDelay(subtitles, delta)
        const time = subtitles ? player.subtitleDelay : player.audioDelay
        const label = subtitles ? Theme.tr("Subtitle delay", "Задержка субтитров")
                                : Theme.tr("Audio delay", "Задержка звука")
        notice(label + "  " + (time >= 0 ? "+" : "") + time.toFixed(1) + " s")
    }
    onPlayerChanged: {
        panel = ""
        trackChoices = []
        previewDelay?.stop()
        if (previewCard)
            previewCard.active = false
    }
    onPipChanged: panel = ""

    component TransportButton: Button {
        id: button
        property string glyph: ""
        property int iconSize: 22
        property bool selected: false
        width: 36
        height: width
        hoverEnabled: true
        scale: down ? .86 : hovered ? 1.055 : 1
        Behavior on scale { NumberAnimation { duration: 145; easing.type: Easing.OutCubic } }
        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: button.glyph
                width: button.iconSize
                height: width
                color: transport.ink
                opacity: button.enabled ? 1 : .38
            }
        }
        background: Rectangle {
            radius: width / 2
            color: button.selected || button.down ? Theme.press : button.hovered ? Theme.hover : "transparent"
            border.width: button.visualFocus ? 1 : 0
            border.color: transport.ink
        }
        GlassHint {
            target: button
            text: button.text
            visible: button.hovered && !button.down
        }
    }
    component TransportSlider: Slider {
        id: control
        property int knob: 13
        padding: 7
        background: Rectangle {
            x: control.leftPadding + control.knob / 2
            y: (control.height - height) / 2
            width: control.availableWidth - control.knob
            height: 4
            radius: height / 2
            color: Qt.rgba(transport.ink.r, transport.ink.g, transport.ink.b, .23)
            Rectangle {
                width: parent.width * control.visualPosition
                height: parent.height
                radius: parent.radius
                color: transport.ink
            }
        }
        handle: Rectangle {
            x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
            y: (control.height - height) / 2
            width: control.knob
            height: width
            radius: height / 2
            color: transport.ink
            scale: control.pressed || control.hovered ? 1.18 : 1
            Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        }
    }
    component DockClock: Text {
        color: transport.ink
        font.family: Theme.uiFont
        font.pixelSize: 14
        font.weight: Font.DemiBold
    }

    GlassPanel {
        id: dock
        objectName: "playbackDock"
        frost: transport.frost
        visible: transport.videoReady
        width: Math.min(parent.width - (transport.pip ? 24 : 44), transport.pip ? 300 : 820,
                        Math.max(transport.pip ? 236 : 704, parent.width * (transport.pip ? .78 : .56)))
        height: transport.pip ? 62 : 126
        radius: transport.pip ? 22 : 34
        x: (parent.width - width) / 2
        y: parent.height - height - (transport.pip ? 12 : 22)
        readonly property real midRow: transport.pip ? height / 2 : 40
        readonly property bool extras: !transport.pip && width >= 635
        HoverHandler {
            id: dockHover
            onHoveredChanged: transport.activity()
        }

        TransportButton {
            id: play
            objectName: "videoPlay"
            width: transport.pip ? 46 : 62
            x: (dock.width - width) / 2 - (transport.pip ? 20 : 0)
            y: dock.midRow - height / 2
            glyph: transport.player?.paused ? "play" : "pause"
            iconSize: transport.pip ? 25 : 32
            text: transport.player?.paused ? Theme.tr("Play", "Воспроизвести") : Theme.tr("Pause", "Пауза")
            onClicked: transport.player.togglePlayback()
        }
        TransportButton {
            objectName: "videoSkipBack"
            width: transport.pip ? 34 : 40
            x: play.x - width - (transport.pip ? 12 : 28)
            y: dock.midRow - height / 2
            glyph: "skipBack"
            enabled: transport.player?.seekable ?? false
            text: Theme.tr("Back %1 seconds", "Назад на %1 с").arg(transport.seekStep)
            onClicked: transport.player.seekBy(-transport.seekStep)
        }
        TransportButton {
            id: skipForward
            objectName: "videoSkipForward"
            width: transport.pip ? 34 : 40
            x: play.x + play.width + (transport.pip ? 12 : 28)
            y: dock.midRow - height / 2
            glyph: "skipForward"
            enabled: transport.player?.seekable ?? false
            text: Theme.tr("Forward %1 seconds", "Вперёд на %1 с").arg(transport.seekStep)
            onClicked: transport.player.seekBy(transport.seekStep)
        }
        TransportButton {
            id: mute
            objectName: "videoMute"
            visible: !transport.pip
            x: 20
            y: dock.midRow - height / 2
            glyph: transport.player?.muted ? "muted" : "volume"
            text: transport.player?.muted ? Theme.tr("Unmute", "Включить звук") : Theme.tr("Mute", "Выключить звук")
            onClicked: transport.player.toggleMute()
        }
        TransportSlider {
            objectName: "videoVolume"
            visible: mute.visible && width >= 32
            x: mute.x + mute.width + 4
            y: dock.midRow - height / 2
            width: Math.min(110, play.x - x - 83)
            height: 28
            from: 0
            to: 100
            knob: 12
            Accessible.name: Theme.tr("Volume", "Громкость")
            value: transport.player?.muted ? 0 : transport.player?.volume ?? 100
            onMoved: transport.player.setVolume(value)
        }
        Row {
            id: actions
            anchors.right: parent.right
            anchors.rightMargin: transport.pip ? 12 : 20
            y: dock.midRow - 18
            spacing: 8
            TransportButton {
                id: audioButton
                objectName: "videoAudio"
                visible: dock.extras
                glyph: "audioTracks"
                text: Theme.tr("Audio tracks", "Звуковые дорожки")
                selected: transport.panel === "audio"
                onClicked: transport.togglePanel("audio")
            }
            TransportButton {
                id: subtitlesButton
                objectName: "videoSubtitles"
                visible: dock.extras
                glyph: "subtitles"
                text: Theme.tr("Subtitles", "Субтитры")
                selected: transport.panel === "sub"
                onClicked: transport.togglePanel("sub")
            }
            TransportButton {
                id: speedButton
                objectName: "videoSettings"
                visible: dock.extras
                glyph: "speed"
                text: Theme.tr("Playback settings", "Настройки воспроизведения")
                selected: transport.panel === "settings"
                onClicked: transport.togglePanel("settings")
            }
            TransportButton {
                objectName: "videoPip"
                visible: dock.extras || transport.pip
                glyph: "pip"
                text: transport.pip ? Theme.tr("Return to viewer", "Вернуться в просмотрщик")
                                    : Theme.tr("Picture in picture", "Картинка в картинке")
                onClicked: transport.window.toggleVideoPip(transport.player.videoSize)
            }
            TransportButton {
                objectName: "videoFullScreen"
                visible: !transport.pip
                glyph: transport.window.visibility === Window.FullScreen ? "compress" : "expand"
                text: transport.window.visibility === Window.FullScreen ? Theme.tr("Exit full screen", "Выйти из полноэкранного режима")
                                                                        : Theme.tr("Full screen", "Во весь экран")
                onClicked: transport.window.toggleFullScreen()
            }
        }

        DockClock {
            id: elapsed
            x: 24
            y: 85
            width: Math.max(52, implicitWidth)
            text: transport.clock(timeline.pressed ? timeline.value : transport.player?.position ?? 0)
            visible: !transport.pip
        }
        DockClock {
            id: total
            x: dock.width - width - 24
            y: elapsed.y
            width: Math.max(52, implicitWidth)
            horizontalAlignment: Text.AlignRight
            text: transport.duration > 0 ? transport.clock(transport.duration) : "—"
            opacity: .64
            visible: !transport.pip
        }
        TransportSlider {
            id: timeline
            objectName: "videoTimeline"
            property real scrubTarget: -1
            x: elapsed.x + elapsed.width + 5
            y: 78
            width: total.x - 5 - x
            height: 32
            visible: !transport.pip
            enabled: (transport.player?.seekable ?? false) && transport.duration > 0
            to: Math.max(1, transport.duration)
            live: true
            Accessible.name: Theme.tr("Seek", "Позиция воспроизведения")
            Binding on value {
                when: !timeline.pressed
                value: transport.player?.position ?? 0
                restoreMode: Binding.RestoreNone
            }
            onPressedChanged: {
                if (pressed)
                    scrubTarget = -1
                else {
                    if (enabled && scrubTarget >= 0)
                        transport.player.seek(scrubTarget)
                    if (!timelineHover.hovered)
                        dismissPreview()
                }
                transport.activity()
            }
            onMoved: {
                if (pressed) {
                    scrubTarget = value
                    previewAt(value)
                } else if (enabled) {
                    transport.player.seek(value)
                }
            }
            function previewAt(seconds) {
                const next = Math.min(transport.duration, Math.max(0, seconds))
                if (Math.abs(previewCard.seconds - next) < .25 && previewCard.active)
                    return
                previewCard.seconds = next
                previewCard.active = true
                previewDelay.restart()
            }
            function dismissPreview() {
                previewDelay.stop()
                previewCard.active = false
                transport.player?.clearPreview()
            }
            HoverHandler {
                id: timelineHover
                onPointChanged: {
                    if (hovered && timeline.enabled && !timeline.pressed)
                        timeline.previewAt(transport.duration
                                           * (point.position.x - timeline.leftPadding) / timeline.availableWidth)
                }
                onHoveredChanged: {
                    if (!hovered && !timeline.pressed)
                        timeline.dismissPreview()
                }
            }
        }
        Repeater {
            model: [transport.player?.loopStart ?? -1, transport.player?.loopEnd ?? -1]
            Rectangle {
                required property real modelData
                x: timeline.x + 14 + Math.max(0, Math.min(1, modelData / Math.max(.1, transport.duration))) * (timeline.width - 28)
                y: timeline.y + 8
                width: 2
                height: 16
                radius: 1
                color: Theme.accent
                visible: timeline.visible && modelData >= 0
            }
        }
    }

    Timer {
        id: previewDelay
        interval: 160
        onTriggered: {
            transport.player?.clearPreview()
            transport.player?.requestPreview(previewCard.seconds)
        }
    }
    GlassPanel {
        id: previewCard
        objectName: "videoPreviewCard"
        property real seconds: 0
        property bool active: false
        frost: transport.frost
        interactive: false
        opacity: active && transport.panel.length === 0 && !transport.pip && dock.visible ? 1 : 0
        visible: opacity > .01
        Behavior on opacity { NumberAnimation { duration: 150 } }
        width: 168
        height: 116
        radius: 17
        x: Math.max(12, Math.min(parent.width - width - 12, dock.x + timeline.x
                                + seconds / Math.max(.1, transport.duration) * timeline.width - width / 2))
        y: dock.y - height - 12
        FrameView { id: emptyFrame; visible: false }
        FrameView {
            x: 7
            y: 7
            width: parent.width - 14
            height: 84
            image: transport.player?.previewFrame ?? emptyFrame.image
        }
        DockClock {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 94
            text: transport.clock(previewCard.seconds)
            font.pixelSize: 12
        }
    }

    Popover {
        id: options
        objectName: "videoOptions"
        frost: transport.frost
        open: transport.panel.length > 0 && dock.visible && !transport.pip
        width: transport.panel === "settings" ? 328 : 234
        height: panelBody.implicitHeight + 2 * padding
        x: Math.max(12, dock.x + dock.width - width - 20)
        y: dock.y - height - 12
        originX: Math.max(0, Math.min(width, dock.x + actions.x
                                     + (transport.panel === "audio" ? audioButton.x
                                        : transport.panel === "sub" ? subtitlesButton.x : speedButton.x)
                                     + 18 - x))
        onDismissed: transport.panel = ""

        Column {
            id: panelBody
            width: parent.width
            spacing: 5
            DockClock {
                visible: transport.panel !== "settings"
                x: 8
                text: transport.panel === "audio" ? Theme.tr("Audio tracks", "Звуковые дорожки")
                    : Theme.tr("Subtitles", "Субтитры")
            }
            Column {
                id: speedControls
                width: parent.width
                spacing: 8
                visible: transport.panel === "settings"
                DockClock {
                    x: 8
                    text: Theme.tr("Playback speed", "Скорость воспроизведения")
                    font.pixelSize: 17
                }
                Text {
                    objectName: "videoSpeedValue"
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: transport.formatSpeed(transport.speedPercent)
                    color: Theme.accent
                    font.family: Theme.uiFont
                    font.pixelSize: 44
                    font.weight: Font.DemiBold
                }
                EditRuler {
                    id: speedRuler
                    objectName: "videoSpeedRuler"
                    width: parent.width
                    height: 64
                    minimum: 50
                    maximum: 300
                    step: 5
                    majorEvery: 50
                    majorTickHeight: 28
                    minorTickHeight: 16
                    value: transport.speedPercent
                    Accessible.name: Theme.tr("Playback speed", "Скорость воспроизведения")
                    onVisibleChanged: if (!visible) stopFlick()
                    onAdjusted: percent => {
                        if (visible && transport.panel === "settings")
                            transport.player?.setSpeed(percent / 100)
                    }
                }
                Row {
                    id: speedPresets
                    width: parent.width
                    spacing: 8
                    Repeater {
                        model: [80, 100, 125, 150, 200]
                        LabelButton {
                            id: ratePreset
                            required property int modelData
                            objectName: "videoRate-" + modelData
                            width: (speedPresets.width - 4 * speedPresets.spacing) / 5
                            height: 34
                            text: transport.formatSpeed(modelData)
                            selected: transport.speedPercent === modelData
                            onClicked: {
                                speedRuler.stopFlick()
                                transport.player?.setSpeed(modelData / 100)
                            }
                            background: Rectangle {
                                radius: height / 2
                                color: ratePreset.selected ? Theme.accent
                                     : ratePreset.down || ratePreset.hovered ? Theme.fieldHover : Theme.field
                                border.width: ratePreset.visualFocus ? 1 : 0
                                border.color: Theme.text
                            }
                        }
                    }
                }
                Item { width: 1; height: 3 }
            }
            LabelButton {
                visible: transport.panel === "settings"
                width: parent.width
                height: 30
                text: Theme.tr("Skip interval", "Шаг перемотки") + "  ·  " + transport.seekStep + " s"
                onClicked: transport.seekStep = transport.seekStep === 10 ? 5 : 10
            }
            LabelButton {
                visible: transport.panel === "settings"
                width: parent.width
                height: 30
                text: Theme.tr("Save frame", "Сохранить кадр")
                onClicked: transport.captureFrame()
            }
            LabelButton {
                visible: transport.panel === "settings"
                width: parent.width
                height: 30
                text: Theme.tr("Open video address", "Открыть адрес видео")
                onClicked: {
                    transport.panel = ""
                    transport.window.openVideoAddress()
                }
            }
            LabelButton {
                visible: transport.panel === "sub"
                width: parent.width
                height: 30
                text: Theme.tr("Off", "Выключены")
                selected: !transport.trackChoices.some(track => track.selected)
                onClicked: transport.changeTrack(0)
            }
            ListView {
                width: parent.width
                height: Math.min(6, count) * 32
                visible: transport.panel === "audio" || transport.panel === "sub"
                clip: true
                model: transport.trackChoices
                delegate: LabelButton {
                    required property var modelData
                    width: ListView.view.width
                    height: 32
                    text: modelData.label || Theme.tr("Track %1", "Дорожка %1").arg(modelData.id)
                    selected: modelData.selected
                    onClicked: transport.changeTrack(modelData.id)
                }
            }
            DockClock {
                x: 8
                opacity: .68
                visible: transport.panel === "audio" && transport.trackChoices.length === 0
                text: Theme.tr("No audio tracks", "Звуковых дорожек нет")
                font.pixelSize: 12
            }
        }
    }
}
