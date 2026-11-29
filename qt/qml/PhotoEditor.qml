import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import VetroLook.Shell

Item {
    id: editor
    required property PhotoEdits edits
    required property FrostBackdrop frost
    required property Item photoLayer
    required property Item chrome
    required property rect photo
    required property real dockTop
    property bool open: false
    property string tool: ""
    property int shape: PhotoEdits.Rectangle
    property real aspect: 0
    property int swatch: 0
    property real thickness: 4
    property var points: []
    property rect selection: Qt.rect(.1, .1, .8, .8)
    readonly property bool drawing: tool === "draw" || tool === "arrow" || tool === "select"
    readonly property bool operating: open && (tool === "crop" || drawing) && !edits.busy
    readonly property var colours: ["#ff4540", "#ffc733", "#4dd973", "#54a4ff", "#fff5df", "#17181e"]
    readonly property color ink: colours[swatch]
    signal refitRequested()
    signal zoomRequested(real delta, point anchor)

    function chooseTool(next) {
        tool = tool === next ? "" : next
        points = []
        if (tool === "crop") {
            selection = Qt.rect(.1, .1, .8, .8)
            aspect = 0
        }
    }
    function setAspect(ratio) {
        aspect = ratio
        if (!ratio || photo.width <= 0 || photo.height <= 0)
            return
        const r = selection
        const a = ratio * photo.height / photo.width
        const w = Math.min(1, a, Math.sqrt(r.width * r.height * a))
        const h = w / a
        selection = Qt.rect(clamp(r.x + (r.width - w) / 2, 0, 1 - w),
                            clamp(r.y + (r.height - h) / 2, 0, 1 - h), w, h)
    }
    function clamp(value, low, high) {
        return Math.max(low, Math.min(high, value))
    }
    function resizeCrop(start, dx, dy, sx, sy) {
        const minW = Math.min(.25, 24 / photo.width)
        const minH = Math.min(.25, 24 / photo.height)
        if (sx === 0 && sy === 0) {
            selection = Qt.rect(clamp(start.x + dx, 0, 1 - start.width),
                                clamp(start.y + dy, 0, 1 - start.height), start.width, start.height)
            return
        }
        const right = start.x + start.width
        const bottom = start.y + start.height
        const left = sx < 0 ? clamp(start.x + dx, 0, right - minW) : start.x
        const top = sy < 0 ? clamp(start.y + dy, 0, bottom - minH) : start.y
        const width = (sx > 0 ? clamp(right + dx, left + minW, 1) : right) - left
        const height = (sy > 0 ? clamp(bottom + dy, top + minH, 1) : bottom) - top
        if (!aspect) {
            selection = Qt.rect(left, top, width, height)
            return
        }
        const ratio = aspect * photo.height / photo.width
        const ax = sx < 0 ? right : sx > 0 ? start.x : start.x + start.width / 2
        const ay = sy < 0 ? bottom : sy > 0 ? start.y : start.y + start.height / 2
        const roomX = sx < 0 ? ax : sx > 0 ? 1 - ax : 2 * Math.min(ax, 1 - ax)
        const roomY = sy < 0 ? ay : sy > 0 ? 1 - ay : 2 * Math.min(ay, 1 - ay)
        const maxW = Math.min(roomX, roomY * ratio)
        const w = clamp(sx === 0 ? height * ratio : width, Math.min(minW, maxW), maxW)
        const h = w / ratio
        selection = Qt.rect(ax - (sx < 0 ? w : sx > 0 ? 0 : w / 2),
                            ay - (sy < 0 ? h : sy > 0 ? 0 : h / 2), w, h)
    }
    function applyCrop() {
        edits.crop(selection)
        tool = ""
        refitRequested()
    }
    function rotate(step) {
        edits.rotate(step)
        refitRequested()
    }
    function undo() {
        const size = edits.size
        edits.undo()
        if (edits.size.width !== size.width || edits.size.height !== size.height)
            refitRequested()
    }
    function save() { output.open() }

    Spring {
        id: reveal
        target: editor.open ? 1 : 0
        stiffness: 500
        dampingRatio: .88
        Component.onCompleted: snap(0)
    }
    component ToolRow: Button {
        id: row
        required property string glyph
        required property string toolId
        width: parent.width
        height: 54
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: text
        readonly property bool selected: editor.tool === toolId
        background: Rectangle {
            radius: 17
            color: row.down ? Theme.press : row.selected || row.hovered ? Theme.fieldHover : Theme.field
            border.width: row.visualFocus ? 1 : 0
            border.color: Theme.accent
        }
        contentItem: Item {
            Icon {
                x: 15
                anchors.verticalCenter: parent.verticalCenter
                width: 24
                height: 24
                name: row.glyph
                color: row.selected ? Theme.accent : Theme.text
            }
            Text {
                x: 55
                anchors.verticalCenter: parent.verticalCenter
                text: row.text
                color: row.selected ? Theme.accent : Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
            Icon {
                x: parent.width - 26
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                name: "chevron"
                color: Theme.dim
                rotation: row.selected ? 90 : 0
            }
        }
        onClicked: editor.chooseTool(toolId)
    }
    component OptionButton: LabelButton {
        id: option
        height: 34
        background: Rectangle {
            radius: 13
            color: option.selected ? Theme.accent : option.down ? Theme.press : option.hovered ? Theme.fieldHover : Theme.field
        }
    }
    GlassPanel {
        id: tools
        objectName: "editorTools"
        parent: editor.chrome
        z: 3
        frost: editor.frost
        x: parent.width - width - 16 + (1 - reveal.value) * 24
        y: 72
        width: 350
        height: Math.max(120, editor.dockTop - y - 12)
        opacity: Math.max(0, Math.min(1, reveal.value))
        visible: opacity > .003
        enabled: editor.open && !editor.edits.busy

        Column {
            y: 15
            width: parent.width
            spacing: 4
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Edit"
                font.family: Theme.headingFont
                font.pixelSize: 17
                font.weight: Font.Bold
                color: Theme.text
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Theme.tr("Editing tools", "Инструменты редактирования")
                font.family: Theme.uiFont
                font.pixelSize: 12
                color: Theme.dim
            }
        }

        Flickable {
            x: 12
            y: 82
            width: parent.width - 24
            height: parent.height - y - 10
            contentWidth: width
            contentHeight: rows.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Column {
                id: rows
                width: parent.width
                spacing: 8
                ToolRow { objectName: "editorCrop"; glyph: "crop"; toolId: "crop"; text: Theme.tr("Crop", "Обрезка") }
                ToolRow { objectName: "editorRotate"; glyph: "rotate"; toolId: "rotate"; text: Theme.tr("Rotate", "Повернуть") }
                Item { width: 1; height: 6 }
                ToolRow { objectName: "editorDraw"; glyph: "pen"; toolId: "draw"; text: Theme.tr("Draw", "Рисование") }
                ToolRow { objectName: "editorArrow"; glyph: "arrow"; toolId: "arrow"; text: Theme.tr("Arrow", "Стрелка") }
                Item { width: 1; height: 6 }
                ToolRow { objectName: "editorSelect"; glyph: "select"; toolId: "select"; text: Theme.tr("Select", "Выделение") }

                Row {
                    visible: editor.tool === "crop"
                    spacing: 6
                    Repeater {
                        model: [0, 1, 4 / 3, 3 / 2, 16 / 9]
                        OptionButton {
                            required property int index
                            required property real modelData
                            width: (rows.width - 24) / 5.4 * (index === 0 ? 1.4 : 1)
                            text: [Theme.tr("Free", "Свободно"), "1:1", "4:3", "3:2", "16:9"][index]
                            selected: editor.aspect === modelData
                            onClicked: editor.setAspect(modelData)
                        }
                    }
                }
                Row {
                    visible: editor.tool === "crop"
                    spacing: 6
                    OptionButton {
                        width: (rows.width - 6) / 2
                        text: Theme.tr("Cancel", "Отмена")
                        onClicked: editor.chooseTool("crop")
                    }
                    OptionButton {
                        objectName: "editorApplyCrop"
                        width: (rows.width - 6) / 2
                        text: Theme.tr("Apply", "Применить")
                        selected: true
                        onClicked: editor.applyCrop()
                    }
                }
                Row {
                    visible: editor.tool === "rotate"
                    spacing: 6
                    OptionButton {
                        width: (rows.width - 6) / 2
                        text: Theme.tr("Rotate left", "Повернуть влево")
                        onClicked: editor.rotate(-1)
                    }
                    OptionButton {
                        width: (rows.width - 6) / 2
                        text: Theme.tr("Rotate right", "Повернуть вправо")
                        onClicked: editor.rotate(1)
                    }
                }
                Row {
                    visible: editor.tool === "select"
                    spacing: 6
                    OptionButton {
                        width: (rows.width - 6) / 2
                        text: Theme.tr("Rectangle", "Прямоугольник")
                        selected: editor.shape === PhotoEdits.Rectangle
                        onClicked: editor.shape = PhotoEdits.Rectangle
                    }
                    OptionButton {
                        width: (rows.width - 6) / 2
                        text: Theme.tr("Ellipse", "Овал")
                        selected: editor.shape === PhotoEdits.Ellipse
                        onClicked: editor.shape = PhotoEdits.Ellipse
                    }
                }
                Row {
                    visible: editor.drawing
                    spacing: 6
                    Repeater {
                        model: editor.colours
                        delegate: Rectangle {
                            required property int index
                            required property color modelData
                            width: (rows.width - 30) / 6
                            height: 30
                            radius: 8
                            color: modelData
                            border.color: Theme.text
                            border.width: editor.swatch === index ? 2 : 0
                            TapHandler { onTapped: editor.swatch = parent.index }
                        }
                    }
                }
                Row {
                    visible: editor.drawing
                    spacing: 6
                    Repeater {
                        model: [2, 4, 9]
                        OptionButton {
                            required property int modelData
                            width: (rows.width - 12) / 3
                            text: modelData.toString()
                            selected: editor.thickness === modelData
                            onClicked: editor.thickness = modelData
                        }
                    }
                }
                OptionButton {
                    visible: editor.drawing || editor.edits.dirty
                    enabled: editor.edits.dirty
                    glyph: "back"
                    width: parent.width
                    text: Theme.tr("Undo", "Отменить")
                    onClicked: editor.undo()
                }
            }
        }
    }
    Item {
        id: toolsOnPhoto
        parent: editor.photoLayer
        anchors.fill: parent
        z: 1
        visible: editor.operating
        clip: true
        onVisibleChanged: if (!visible) editor.points = []

        MouseArea {
            id: gestures
            anchors.fill: parent
            enabled: editor.operating
            hoverEnabled: true
            cursorShape: editor.drawing ? Qt.CrossCursor : Qt.ArrowCursor
            property rect start
            property point pressPoint
            property int handle: -1
            readonly property var offsets: [[0, 0], [.5, 0], [1, 0], [1, .5], [1, 1], [.5, 1], [0, 1], [0, .5]]
            function normalized(mouse) {
                const r = editor.photo
                return Qt.point(editor.clamp((mouse.x - r.x) / Math.max(1, r.width), 0, 1),
                                editor.clamp((mouse.y - r.y) / Math.max(1, r.height), 0, 1))
            }
            onPressed: mouse => {
                const r = editor.photo
                if (editor.tool === "crop") {
                    start = editor.selection
                    pressPoint = normalized(mouse)
                    handle = offsets.findIndex(offset =>
                        Math.abs(mouse.x - (r.x + (start.x + start.width * offset[0]) * r.width)) < 12
                        && Math.abs(mouse.y - (r.y + (start.y + start.height * offset[1]) * r.height)) < 12)
                    if (handle < 0 && pressPoint.x >= start.x && pressPoint.x <= start.x + start.width
                        && pressPoint.y >= start.y && pressPoint.y <= start.y + start.height)
                        handle = 8
                    mouse.accepted = handle >= 0
                } else if (mouse.x >= r.x && mouse.x <= r.x + r.width && mouse.y >= r.y && mouse.y <= r.y + r.height) {
                    editor.points = [normalized(mouse)]
                } else {
                    mouse.accepted = false
                }
            }
            onPositionChanged: mouse => {
                if (!pressed)
                    return
                const p = normalized(mouse)
                if (editor.tool === "crop" && handle >= 0) {
                    const h = handle === 8 ? [.5, .5] : offsets[handle]
                    editor.resizeCrop(start, p.x - pressPoint.x, p.y - pressPoint.y, h[0] * 2 - 1, h[1] * 2 - 1)
                } else if (editor.drawing && editor.points.length > 0) {
                    editor.points = editor.tool === "draw" ? editor.points.concat(p) : [editor.points[0], p]
                }
            }
            onReleased: mouse => {
                if (editor.drawing && editor.points.length > 0) {
                    const kind = editor.tool === "draw" ? PhotoEdits.Pen : editor.tool === "arrow" ? PhotoEdits.Arrow : editor.shape
                    editor.edits.mark(kind, editor.points.concat(normalized(mouse)), editor.ink,
                                      editor.thickness / Math.max(1, Math.min(editor.photo.width, editor.photo.height)))
                }
                editor.points = []
                handle = -1
            }
            onCanceled: { editor.points = []; handle = -1 }
            onWheel: wheel => {
                const delta = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y * 3 : wheel.angleDelta.y
                editor.zoomRequested(delta, Qt.point(wheel.x, wheel.y))
            }
        }

        Canvas {
            id: preview
            anchors.fill: parent
            visible: editor.drawing
            onPaint: {
                const c = getContext("2d")
                c.reset()
                const points = editor.points
                if (points.length < 2)
                    return
                const r = editor.photo
                const display = p => Qt.point(r.x + p.x * r.width, r.y + p.y * r.height)
                const first = display(points[0])
                const last = display(points[points.length - 1])
                c.beginPath()
                c.strokeStyle = editor.ink
                c.lineWidth = editor.thickness
                c.lineCap = "round"
                c.lineJoin = "round"
                if (editor.tool === "select") {
                    const x = Math.min(first.x, last.x), y = Math.min(first.y, last.y)
                    const w = Math.abs(last.x - first.x), h = Math.abs(last.y - first.y)
                    if (editor.shape === PhotoEdits.Rectangle)
                        c.rect(x, y, w, h)
                    else
                        c.ellipse(x, y, w, h)
                } else {
                    c.moveTo(first.x, first.y)
                    for (let i = 1; i < points.length; ++i) {
                        const p = display(points[i])
                        c.lineTo(p.x, p.y)
                    }
                    if (editor.tool === "arrow") {
                        const length = Math.hypot(last.x - first.x, last.y - first.y)
                        if (length > 1) {
                            const dx = (last.x - first.x) / length
                            const dy = (last.y - first.y) / length
                            const head = Math.min(length / 2, editor.thickness * 4)
                            c.moveTo(last.x - head * (dx + .55 * dy), last.y - head * (dy - .55 * dx))
                            c.lineTo(last.x, last.y)
                            c.lineTo(last.x - head * (dx - .55 * dy), last.y - head * (dy + .55 * dx))
                        }
                    }
                }
                c.stroke()
            }
            Connections {
                target: editor
                function onPointsChanged() { preview.requestPaint() }
                function onPhotoChanged() { preview.requestPaint() }
            }
        }

        Item {
            id: cropOverlay
            objectName: "editorCropOverlay"
            visible: editor.tool === "crop"
            x: editor.photo.x
            y: editor.photo.y
            width: editor.photo.width
            height: editor.photo.height
            Rectangle { width: parent.width; height: cropBox.y; color: "#85000000" }
            Rectangle { y: cropBox.y + cropBox.height; width: parent.width; height: parent.height - y; color: "#85000000" }
            Rectangle { y: cropBox.y; width: cropBox.x; height: cropBox.height; color: "#85000000" }
            Rectangle { x: cropBox.x + cropBox.width; y: cropBox.y; width: parent.width - x; height: cropBox.height; color: "#85000000" }
            Rectangle {
                id: cropBox
                x: editor.selection.x * parent.width
                y: editor.selection.y * parent.height
                width: editor.selection.width * parent.width
                height: editor.selection.height * parent.height
                color: "transparent"
                border.color: "#fff5e6"
                border.width: 2
                Repeater {
                    model: [1 / 3, 2 / 3]
                    Item {
                        required property real modelData
                        anchors.fill: parent
                        Rectangle { x: parent.width * parent.modelData; height: parent.height; width: 1; color: "#70ffffff" }
                        Rectangle { y: parent.height * parent.modelData; width: parent.width; height: 1; color: "#70ffffff" }
                    }
                }
                Repeater {
                    model: gestures.offsets
                    Rectangle {
                        required property var modelData
                        x: parent.width * modelData[0] - width / 2
                        y: parent.height * modelData[1] - height / 2
                        width: 9
                        height: 9
                        radius: 2
                        color: "#fff5e6"
                        border.color: "#99000000"
                    }
                }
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
