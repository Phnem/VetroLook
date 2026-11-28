import QtQuick
import QtQuick.Dialogs
import VetroLook.Shell

FocusScope {
    id: editor
    required property PhotoEdits edits
    required property FrostBackdrop frost
    signal closeRequested()
    property int tool: -1 // Crop; other values are PhotoEdits.Tool.
    property real aspect: 0
    property color ink: Theme.accent
    property real thickness: .009
    property var points: []
    property rect selection: Qt.rect(0, 0, 0, 0)
    property bool confirming: false
    property bool workSaved: false

    function cancelGesture() {
        points = []
        selection = Qt.rect(0, 0, 0, 0)
        preview.requestPaint()
    }
    function leave() {
        if (edits.dirty && !workSaved && !confirming)
            confirming = true
        else
            closeRequested()
    }
    Keys.onEscapePressed: leave()
    Connections {
        target: editor.edits
        function onChanged() { editor.workSaved = false; editor.confirming = false }
        function onSaved(success) { editor.workSaved = success }
    }

    Rectangle { anchors.fill: parent; color: Theme.backdrop }

    component ToolButton: LabelButton { width: implicitWidth; implicitWidth: 104 }
    GlassPanel {
        id: toolbar
        x: 14
        y: 14
        width: parent.width - 28
        height: commands.height + 12
        frost: editor.frost
        Flow {
            id: commands
            enabled: !editor.edits.busy
            x: 8
            y: 6
            width: parent.width - 16
            spacing: 5
            ToolButton {
                objectName: "editorCrop"
                text: Theme.tr("Crop", "Обрезка")
                selected: editor.tool < 0
                onClicked: { editor.tool = -1; editor.cancelGesture() }
            }
            Repeater {
                model: [Theme.tr("Draw", "Рисование"), Theme.tr("Arrow", "Стрелка"),
                        Theme.tr("Rectangle", "Прямоугольник"), Theme.tr("Ellipse", "Овал")]
                ToolButton {
                    required property int index
                    required property string modelData
                    text: modelData
                    selected: editor.tool === index
                    onClicked: { editor.tool = index; editor.cancelGesture() }
                }
            }
            IconButton {
                glyph: "rotate"
                text: Theme.tr("Rotate left", "Повернуть влево")
                onClicked: { editor.cancelGesture(); editor.edits.rotate(-1) }
            }
            IconButton {
                glyph: "rotate"
                text: Theme.tr("Rotate right", "Повернуть вправо")
                onClicked: { editor.cancelGesture(); editor.edits.rotate(1) }
            }
            ToolButton {
                text: Theme.tr("Undo", "Отменить")
                enabled: editor.edits.dirty
                onClicked: { editor.cancelGesture(); editor.edits.undo() }
            }
            ToolButton {
                objectName: "editorSave"
                text: Theme.tr("Save copy…", "Сохранить копию…")
                selected: true
                width: 148
                enabled: editor.edits.dirty && !editor.edits.busy
                onClicked: output.open()
            }
            ToolButton {
                text: editor.confirming ? Theme.tr("Discard edits", "Сбросить правки")
                                        : Theme.tr("Close", "Закрыть")
                onClicked: editor.leave()
            }
        }
    }

    GlassPanel {
        id: options
        x: 14
        y: toolbar.y + toolbar.height + 8
        width: Math.min(parent.width - 28, controls.width + 16)
        height: 44
        frost: editor.frost
        Row {
            id: controls
            enabled: !editor.edits.busy
            anchors.centerIn: parent
            spacing: 6
            Repeater {
                model: editor.tool < 0 ? [0, 1, 4 / 3, 3 / 2, 16 / 9] : []
                LabelButton {
                    required property int index
                    required property real modelData
                    width: 66
                    text: [Theme.tr("Free", "Свободно"), "1:1", "4:3", "3:2", "16:9"][index]
                    selected: editor.aspect === modelData
                    onClicked: { editor.aspect = modelData; editor.cancelGesture() }
                }
            }
            LabelButton {
                width: 94
                visible: editor.tool < 0
                selected: true
                enabled: editor.selection.width > 0 && editor.selection.height > 0
                text: Theme.tr("Apply", "Применить")
                onClicked: { editor.edits.crop(editor.selection); editor.cancelGesture() }
            }
            Repeater {
                model: editor.tool >= 0 ? [Theme.accent, "#fbd54a", "#65d28a", "#44a7fa", "#ffffff", "#252729"] : []
                Rectangle {
                    required property color modelData
                    width: 26
                    height: 26
                    radius: 13
                    anchors.verticalCenter: parent.verticalCenter
                    color: modelData
                    border.color: Theme.text
                    border.width: editor.ink === modelData ? 2 : 0
                    TapHandler { onTapped: editor.ink = parent.modelData }
                }
            }
            Repeater {
                model: editor.tool >= 0 ? [.005, .009, .017] : []
                LabelButton {
                    required property int index
                    required property real modelData
                    width: 38
                    text: ["2", "4", "8"][index]
                    selected: editor.thickness === modelData
                    onClicked: editor.thickness = modelData
                }
            }
        }
    }

    Item {
        id: workspace
        anchors.top: options.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 14
        readonly property real fit: editor.edits.size.width > 0 && editor.edits.size.height > 0
            ? Math.min(width / editor.edits.size.width, height / editor.edits.size.height) : 0
        FrameView {
            id: draft
            anchors.centerIn: parent
            width: editor.edits.size.width * workspace.fit
            height: editor.edits.size.height * workspace.fit
            image: editor.edits.image
            clip: true

            Canvas {
                id: preview
                anchors.fill: parent
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    const p = editor.points
                    if (editor.tool < 0 || p.length < 2)
                        return
                    const first = p[0]
                    const last = p[p.length - 1]
                    c.beginPath()
                    c.strokeStyle = editor.ink
                    c.lineWidth = Math.max(1, editor.thickness * Math.min(width, height))
                    c.lineCap = "round"
                    c.lineJoin = "round"
                    if (editor.tool === PhotoEdits.Rectangle || editor.tool === PhotoEdits.Ellipse) {
                        const x = Math.min(first.x, last.x) * width
                        const y = Math.min(first.y, last.y) * height
                        const w = Math.abs(first.x - last.x) * width
                        const h = Math.abs(first.y - last.y) * height
                        if (editor.tool === PhotoEdits.Rectangle)
                            c.rect(x, y, w, h)
                        else
                            c.ellipse(x, y, w, h)
                    } else {
                        c.moveTo(first.x * width, first.y * height)
                        for (let i = 1; i < p.length; ++i)
                            c.lineTo(p[i].x * width, p[i].y * height)
                    }
                    c.stroke()
                }
            }
            Rectangle {
                visible: editor.tool < 0 && width > 0 && height > 0
                x: editor.selection.x * parent.width
                y: editor.selection.y * parent.height
                width: editor.selection.width * parent.width
                height: editor.selection.height * parent.height
                color: "#22ffffff"
                border.color: Theme.accent
                border.width: 2
            }
            MouseArea {
                anchors.fill: parent
                enabled: !editor.edits.busy
                cursorShape: Qt.CrossCursor
                function point(mouse) {
                    return Qt.point(Math.max(0, Math.min(1, mouse.x / width)),
                                    Math.max(0, Math.min(1, mouse.y / height)))
                }
                function updateGesture(p) {
                    const first = editor.points[0]
                    if (editor.tool < 0) {
                        let dx = p.x - first.x
                        let dy = p.y - first.y
                        if (editor.aspect > 0) {
                            const ratio = editor.aspect * height / width
                            const w = Math.min(Math.abs(dx), Math.abs(dy) * ratio)
                            dx = Math.sign(dx) * w
                            dy = Math.sign(dy) * w / ratio
                        }
                        editor.selection = Qt.rect(first.x + Math.min(0, dx), first.y + Math.min(0, dy),
                                                  Math.abs(dx), Math.abs(dy))
                    } else {
                        editor.points = editor.tool === PhotoEdits.Pen ? editor.points.concat(p) : [first, p]
                        preview.requestPaint()
                    }
                }
                onPressed: mouse => {
                    editor.confirming = false
                    editor.cancelGesture()
                    editor.points = [point(mouse)]
                }
                onPositionChanged: mouse => { if (pressed) updateGesture(point(mouse)) }
                onReleased: mouse => {
                    updateGesture(point(mouse))
                    if (editor.tool >= 0) {
                        editor.edits.mark(editor.tool, editor.points, editor.ink, editor.thickness)
                        editor.cancelGesture()
                    }
                }
                onCanceled: editor.cancelGesture()
            }
        }
    }
    FileDialog {
        id: output
        fileMode: FileDialog.SaveFile
        title: Theme.tr("Save an edited copy", "Сохранить отредактированную копию")
        defaultSuffix: "png"
        nameFilters: ["PNG (*.png)", "JPEG (*.jpg *.jpeg)"]
        onAccepted: editor.edits.saveCopy(selectedFile)
    }
}
