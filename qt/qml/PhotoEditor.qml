import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import VetroLook.Shell

Item {
    id: editor
    objectName: "photoEditor"
    required property PhotoEdits edits
    required property FrostBackdrop frost
    required property Item photoLayer
    required property Item chrome
    required property rect photo
    required property real dockTop
    property bool open: false
    property string tool: ""
    property string picker: ""
    property string pickedLabel: ""
    property int angle: 0
    property int shape: PhotoEdits.Rectangle
    property real aspect: 0
    property color ink: "#ff4540"
    property int thickness: 4
    property var points: []
    property rect selection: Qt.rect(0, 0, 1, 1)
    readonly property bool drawing: tool === "draw" || tool === "select"
    readonly property bool operating: open && (tool === "crop" || drawing) && !edits.busy
    readonly property bool scrubbing: tool === "rotate" && angleRuler.moving
    readonly property real morphProgress: Math.max(0, Math.min(1, morph.value))
    readonly property var formats: [
        { label: Theme.tr("Free", "Свободно"), value: 0, key: "free" },
        { label: Theme.tr("Original", "Исходный"), value: -1, key: "original" },
        { label: "1:1", value: 1, key: "square" }, { label: "4:5", value: 4 / 5, key: "portrait" },
        { label: "3:2", value: 3 / 2, key: "classic" }, { label: "4:3", value: 4 / 3, key: "fourThree" },
        { label: "16:9", value: 16 / 9, key: "wide" }, { label: "9:16", value: 9 / 16, key: "vertical" }
    ]
    readonly property var angles: [
        { label: Theme.tr("90° left", "90° влево"), value: -90, key: "left" },
        { label: "180°", value: 180, key: "half" },
        { label: Theme.tr("90° right", "90° вправо"), value: 90, key: "right" }
    ]
    readonly property var shapes: [
        { label: Theme.tr("Ellipse", "Овал"), glyph: "ellipse", value: PhotoEdits.Ellipse, key: "ellipse" },
        { label: Theme.tr("Rectangle", "Прямоугольник"), glyph: "select", value: PhotoEdits.Rectangle, key: "rectangle" },
        { label: Theme.tr("Dashed", "Пунктир"), glyph: "dashed", value: PhotoEdits.DashedRectangle, key: "dashed" },
        { label: Theme.tr("Arrow", "Стрелка"), glyph: "arrow", value: PhotoEdits.Arrow, key: "arrow" }
    ]
    readonly property var choices: picker === "format" ? formats : picker === "angle" ? angles : shapes
    signal refitRequested()
    signal zoomRequested(real delta, point anchor)
    signal angleRequested(int angle, bool animated)
    signal rotationFinished(int angle, bool accepted)

    function chooseTool(next) {
        if (tool.length > 0 || edits.busy)
            return
        picker = ""
        pickedLabel = ""
        points = []
        aspect = 0
        angle = 0
        selection = Qt.rect(0, 0, 1, 1)
        if (next === "draw" || next === "select")
            edits.beginBatch()
        tool = next
        refitRequested()
    }
    function finishTool(accepted) {
        if (tool === "crop" && accepted)
            edits.crop(selection)
        else if (tool === "rotate")
            rotationFinished(angle, accepted)
        else if (drawing)
            edits.finishBatch(accepted)
        points = []
        picker = ""
        tool = ""
        refitRequested()
    }
    function togglePicker(name) {
        picker = picker === name ? "" : name
    }
    function shapePoint(point, modifiers) {
        if (tool !== "select" || shape === PhotoEdits.Arrow || !(modifiers & Qt.ShiftModifier))
            return point
        const first = points[0]
        const sx = point.x < first.x ? -1 : 1
        const sy = point.y < first.y ? -1 : 1
        const width = Math.max(1, photo.width)
        const height = Math.max(1, photo.height)
        const extent = Math.min(Math.max(Math.abs(point.x - first.x) * width, Math.abs(point.y - first.y) * height),
                                (sx < 0 ? first.x : 1 - first.x) * width,
                                (sy < 0 ? first.y : 1 - first.y) * height)
        return Qt.point(first.x + sx * extent / width, first.y + sy * extent / height)
    }
    function choose(entry) {
        if (picker === "format") {
            pickedLabel = entry.label
            if (entry.value < 0) {
                selection = Qt.rect(0, 0, 1, 1)
                setAspect(photo.width / Math.max(1, photo.height))
            } else {
                setAspect(entry.value)
            }
        } else if (picker === "angle") {
            pickedLabel = entry.value + "°"
            angle = entry.value
            angleRequested(angle, true)
        } else if (picker === "shape") {
            shape = entry.value
        }
        picker = ""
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
    Spring {
        id: morph
        target: editor.tool.length > 0 ? 1 : 0
        stiffness: Theme.islandWidth.stiffness
        dampingRatio: .88
        precision: .002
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
        readonly property real progress: editor.morphProgress
        readonly property real expandedHeight: Math.min(Math.max(120, editor.dockTop - 84), 96 + rows.implicitHeight)
        width: 350 + (compact.implicitWidth + 12 - 350) * progress
        height: expandedHeight + (48 - expandedHeight) * progress
        radius: 22 + 2 * progress
        x: parent.width - width - 16 + (1 - reveal.value) * 24
        y: 72 + (14 - 72) * progress
        opacity: Math.max(0, Math.min(1, reveal.value))
        visible: opacity > .003
        enabled: editor.open && !editor.edits.busy

        Item {
            anchors.fill: parent
            clip: true
            opacity: Math.max(0, 1 - tools.progress * 2.25)
            visible: opacity > .003
            enabled: editor.tool.length === 0 && tools.progress < .15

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
                height: Math.max(0, parent.height - y - 10)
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
                    ToolRow { objectName: "editorRotate"; glyph: "rotateRight"; toolId: "rotate"; text: Theme.tr("Rotate", "Повернуть") }
                    Item { width: 1; height: 3 }
                    ToolRow { objectName: "editorDraw"; glyph: "pen"; toolId: "draw"; text: Theme.tr("Draw", "Рисование") }
                    ToolRow { objectName: "editorSelect"; glyph: "shapeChooser"; toolId: "select"; text: Theme.tr("Select", "Выделение") }
                    OptionButton {
                        visible: editor.edits.canUndo
                        glyph: "back"
                        width: parent.width
                        text: Theme.tr("Undo", "Отменить")
                        onClicked: editor.undo()
                    }
                }
            }
        }

        Row {
            id: compact
            objectName: "editorMiniDock"
            anchors.centerIn: parent
            spacing: 4
            opacity: Math.max(0, Math.min(1, (tools.progress - .55) / .45))
            visible: opacity > .003
            enabled: editor.tool.length > 0 && tools.progress > .80

            IconButton {
                objectName: "editorCancelTool"
                glyph: "close"
                text: Theme.tr("Cancel", "Отмена")
                onClicked: editor.finishTool(false)
            }
            IconButton {
                objectName: "editorOptions"
                visible: (editor.tool === "crop" || editor.tool === "rotate") && editor.pickedLabel.length === 0
                glyph: editor.tool === "rotate" ? "rotateRight" : "aspect"
                text: editor.tool === "rotate" ? Theme.tr("Angle", "Угол") : Theme.tr("Aspect ratio", "Формат")
                selected: editor.picker.length > 0
                onClicked: editor.togglePicker(editor.tool === "rotate" ? "angle" : "format")
            }
            LabelButton {
                objectName: "editorChosenOption"
                visible: (editor.tool === "crop" || editor.tool === "rotate") && editor.pickedLabel.length > 0
                selected: editor.picker.length > 0
                text: editor.pickedLabel
                width: Math.max(48, choiceMeasure.advanceWidth + 14)
                height: 40
                onClicked: editor.togglePicker(editor.tool === "rotate" ? "angle" : "format")
                TextMetrics { id: choiceMeasure; text: editor.pickedLabel; font.family: Theme.uiFont; font.pixelSize: 12 }
            }
            IconButton {
                id: colourButton
                objectName: "editorColour"
                visible: editor.drawing
                glyph: "eyedropper"
                text: Theme.tr("Colour", "Цвет")
                selected: editor.picker === "colour"
                onClicked: {
                    if (editor.picker !== "colour")
                        colourPalette.load(editor.ink)
                    editor.togglePicker("colour")
                }
                Rectangle {
                    x: parent.width - 13
                    y: parent.height - 13
                    width: 8
                    height: 8
                    radius: 4
                    color: editor.ink
                    border.width: 1
                    border.color: Theme.text
                }
            }
            IconButton {
                objectName: "editorBrushSize"
                visible: editor.drawing
                glyph: "brushSize"
                text: Theme.tr("Stroke size", "Толщина линии")
                selected: editor.picker === "brush"
                onClicked: editor.togglePicker("brush")
            }
            IconButton {
                objectName: "editorShapeChoice"
                visible: editor.tool === "select"
                glyph: "shapeChooser"
                text: Theme.tr("Shape", "Форма")
                selected: editor.picker === "shape"
                onClicked: editor.togglePicker("shape")
            }
            IconButton {
                objectName: "editorConfirmTool"
                glyph: "check"
                text: Theme.tr("Apply", "Применить")
                selected: true
                onClicked: editor.finishTool(true)
            }
        }
    }

    Popover {
        parent: editor.chrome
        objectName: "editorToolOptions"
        z: 4
        frost: editor.frost
        open: editor.open && editor.tool.length > 0 && editor.picker.length > 0
        x: tools.x + tools.width - width
        y: tools.y + tools.height + 8
        width: editor.picker === "brush" ? 258 : editor.picker === "angle" ? 298
             : editor.picker === "colour" ? 292 : 328
        height: pickerBody.height + padding * 2
        radius: 20
        padding: 9
        originX: editor.picker === "colour"
               ? width - tools.width / 2 + colourButton.x + colourButton.width / 2 - compact.width / 2
               : width - tools.width / 2
        originY: 0
        onDismissed: editor.picker = ""

        Column {
            id: pickerBody
            width: parent.width
            spacing: 4
            Grid {
                id: choiceGrid
                visible: editor.picker === "format" || editor.picker === "angle" || editor.picker === "shape"
                width: parent.width
                columns: editor.picker === "angle" ? 3 : editor.picker === "shape" ? 2 : 4
                spacing: 4
                Repeater {
                    model: editor.choices
                    OptionButton {
                        required property var modelData
                        objectName: "editorOption-" + modelData.key
                        width: (choiceGrid.width - (choiceGrid.columns - 1) * choiceGrid.spacing) / choiceGrid.columns
                        text: modelData.label
                        glyph: modelData.glyph ?? ""
                        selected: editor.picker === "shape" ? editor.shape === modelData.value
                                : editor.picker === "angle" ? editor.angle === modelData.value
                                : editor.pickedLabel === modelData.label
                        onClicked: editor.choose(modelData)
                    }
                }
            }
            Text {
                visible: editor.picker === "brush"
                anchors.horizontalCenter: parent.horizontalCenter
                text: editor.thickness + " px"
                color: Theme.accent
                font.family: Theme.uiFont
                font.pixelSize: 21
                font.weight: Font.DemiBold
            }
            EditRuler {
                objectName: "editorBrushRuler"
                visible: editor.picker === "brush"
                width: parent.width
                height: 45
                minimum: 1
                maximum: 20
                value: editor.thickness
                Accessible.name: Theme.tr("Stroke size", "Толщина линии")
                onAdjusted: pixels => editor.thickness = pixels
            }
            EditorPalette {
                id: colourPalette
                objectName: "editorPalette"
                visible: editor.picker === "colour"
                width: parent.width
                onInkPicked: colour => editor.ink = colour
            }
        }
    }

    GlassPanel {
        parent: editor.chrome
        objectName: "editorRotationDock"
        z: 3
        frost: editor.frost
        width: Math.min(498, parent.width - 32)
        height: 94
        x: (parent.width - width) / 2
        y: parent.height - height - 14 + (1 - opacity) * 20
        radius: 23
        opacity: editor.open && editor.tool === "rotate" ? editor.morphProgress : 0
        visible: opacity > .01
        enabled: editor.tool === "rotate"
        Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 7
            text: editor.angle + "°"
            color: Theme.accent
            font.family: Theme.uiFont
            font.pixelSize: 31
            font.weight: Font.DemiBold
        }
        EditRuler {
            id: angleRuler
            objectName: "editorAngleRuler"
            x: 12
            y: 43
            width: parent.width - 24
            height: 46
            minimum: -180
            maximum: 180
            value: editor.angle
            majorEvery: 15
            Accessible.name: Theme.tr("Rotation angle", "Угол поворота")
            onAdjusted: degrees => {
                editor.angle = degrees
                editor.pickedLabel = ""
                editor.angleRequested(degrees, false)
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
                if (editor.picker === "colour")
                    editor.picker = ""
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
                    editor.points = editor.tool === "draw"
                        ? editor.points.concat(p) : [editor.points[0], editor.shapePoint(p, mouse.modifiers)]
                }
            }
            onReleased: mouse => {
                if (editor.drawing && editor.points.length > 0) {
                    const kind = editor.tool === "draw" ? PhotoEdits.Pen : editor.shape
                    const last = editor.shapePoint(normalized(mouse), mouse.modifiers)
                    const trail = editor.tool === "draw" ? editor.points.concat(last) : [editor.points[0], last]
                    editor.edits.mark(kind, trail, editor.ink,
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
                if (editor.tool === "select" && editor.shape !== PhotoEdits.Arrow) {
                    const x = Math.min(first.x, last.x), y = Math.min(first.y, last.y)
                    const w = Math.abs(last.x - first.x), h = Math.abs(last.y - first.y)
                    if (editor.shape === PhotoEdits.Ellipse) {
                        c.ellipse(x, y, w, h)
                    } else {
                        if (editor.shape === PhotoEdits.DashedRectangle)
                            c.setLineDash([editor.thickness * 3, editor.thickness * 2])
                        c.rect(x, y, w, h)
                    }
                } else {
                    c.moveTo(first.x, first.y)
                    for (let i = 1; i < points.length; ++i) {
                        const p = display(points[i])
                        c.lineTo(p.x, p.y)
                    }
                    if (editor.tool === "select" && editor.shape === PhotoEdits.Arrow) {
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
