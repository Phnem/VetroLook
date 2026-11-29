import QtQuick
import QtQuick.Controls

Column {
    id: editorPalette
    property color ink: "#ff4540"
    property real hue: 0
    property real saturation: 1
    property real value: 1
    readonly property string hex: String(ink).toUpperCase()
    readonly property var swatches: [
        "#FFFFFF", "#202024", "#FF4540", "#FF8B32",
        "#FFD44A", "#39CF83", "#4BAAF5", "#B77AF3"
    ]
    signal inkPicked(color colour)

    spacing: 9
    onVisibleChanged: {
        if (!visible && hexField?.focus)
            hexField.focus = false
    }

    function load(colour) {
        ink = colour
        if (ink.hsvHue >= 0)
            hue = ink.hsvHue
        saturation = ink.hsvSaturation
        value = ink.hsvValue
        hexField.text = hex
    }
    function pick(colour) {
        load(colour)
        inkPicked(ink)
    }
    function adjust(nextHue, nextSaturation, nextValue) {
        hue = Math.max(0, Math.min(.9999, nextHue))
        saturation = Math.max(0, Math.min(1, nextSaturation))
        value = Math.max(0, Math.min(1, nextValue))
        ink = Qt.hsva(hue, saturation, value, 1)
        hexField.text = hex
        inkPicked(ink)
    }
    function commitHex() {
        const entered = hexField.text.trim()
        if (/^#?[0-9a-fA-F]{6}$/.test(entered))
            pick(entered.startsWith("#") ? entered : "#" + entered)
        hexField.text = hex
    }

    Row {
        width: parent.width
        height: 27
        spacing: 8
        Text {
            width: parent.width - currentInk.width - parent.spacing
            anchors.verticalCenter: parent.verticalCenter
            text: Theme.tr("Stroke colour", "Цвет линии")
            color: Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
        Rectangle {
            id: currentInk
            objectName: "editorCurrentInk"
            width: 27
            height: 27
            radius: height / 2
            color: editorPalette.ink
            border.color: Theme.dim
            border.width: 1
        }
    }
    FocusScope {
        id: colourPlane
        objectName: "editorColourPlane"
        width: parent.width
        height: 130
        activeFocusOnTab: true
        Accessible.name: Theme.tr("Saturation and brightness", "Насыщенность и яркость")
        Accessible.description: Theme.tr("Use the arrow keys to adjust the colour",
                                         "Меняйте цвет клавишами со стрелками")
        Keys.onLeftPressed: editorPalette.adjust(editorPalette.hue, editorPalette.saturation - .02, editorPalette.value)
        Keys.onRightPressed: editorPalette.adjust(editorPalette.hue, editorPalette.saturation + .02, editorPalette.value)
        Keys.onUpPressed: editorPalette.adjust(editorPalette.hue, editorPalette.saturation, editorPalette.value + .02)
        Keys.onDownPressed: editorPalette.adjust(editorPalette.hue, editorPalette.saturation, editorPalette.value - .02)

        Rectangle {
            anchors.fill: parent
            radius: 12
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "white" }
                GradientStop { position: 1; color: Qt.hsva(editorPalette.hue, 1, 1, 1) }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: 12
            border.color: colourPlane.activeFocus ? Theme.accent : "#38ffffff"
            border.width: colourPlane.activeFocus ? 2 : 1
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: "black" }
            }
        }
        Rectangle {
            width: 15
            height: width
            x: 6 + (parent.width - width - 12) * editorPalette.saturation
            y: 6 + (parent.height - height - 12) * (1 - editorPalette.value)
            radius: width / 2
            color: editorPalette.ink
            border.color: "white"
            border.width: 2
            Rectangle {
                anchors.fill: parent
                anchors.margins: -1
                radius: width / 2
                color: "transparent"
                border.color: "#aa000000"
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.CrossCursor
            function sample(point) {
                editorPalette.adjust(editorPalette.hue, (point.x - 13.5) / (width - 27),
                               1 - (point.y - 13.5) / (height - 27))
            }
            onPressed: point => { colourPlane.forceActiveFocus(Qt.MouseFocusReason); sample(point) }
            onPositionChanged: point => { if (pressed) sample(point) }
        }
    }
    Slider {
        id: hueSlider
        objectName: "editorHue"
        width: parent.width
        height: 24
        padding: 2
        from: 0
        to: .9999
        stepSize: .005
        value: editorPalette.hue
        Accessible.name: Theme.tr("Hue", "Оттенок")
        onMoved: editorPalette.adjust(value, editorPalette.saturation, editorPalette.value)
        background: Rectangle {
            x: hueSlider.leftPadding
            y: (hueSlider.height - height) / 2
            width: hueSlider.availableWidth
            height: 12
            radius: height / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ff0000" }
                GradientStop { position: 1 / 6; color: "#ffff00" }
                GradientStop { position: 2 / 6; color: "#00ff00" }
                GradientStop { position: .5; color: "#00ffff" }
                GradientStop { position: 4 / 6; color: "#0000ff" }
                GradientStop { position: 5 / 6; color: "#ff00ff" }
                GradientStop { position: 1; color: "#ff0000" }
            }
        }
        handle: Rectangle {
            x: hueSlider.leftPadding + hueSlider.visualPosition * (hueSlider.availableWidth - width)
            y: (hueSlider.height - height) / 2
            width: 18
            height: 18
            radius: 9
            color: Qt.hsva(editorPalette.hue, 1, 1, 1)
            border.color: hueSlider.visualFocus ? Theme.accentInk : "white"
            border.width: 2
        }
    }
    Row {
        width: parent.width
        spacing: 5
        Repeater {
            model: editorPalette.swatches
            Button {
                id: swatch
                required property string modelData
                required property int index
                readonly property bool chosen: editorPalette.hex === modelData
                objectName: "editorSwatch-" + index
                width: (parent.width - parent.spacing * (editorPalette.swatches.length - 1)) / editorPalette.swatches.length
                height: 28
                text: modelData
                Accessible.description: chosen ? Theme.tr("Selected colour", "Выбранный цвет") : ""
                onClicked: editorPalette.pick(modelData)
                contentItem: Item {}
                background: Rectangle {
                    color: swatch.modelData
                    radius: Math.min(10, width / 2)
                    border.color: swatch.chosen || swatch.visualFocus ? Theme.text : Theme.dim
                    border.width: swatch.chosen || swatch.visualFocus ? 2 : 1
                    scale: swatch.down ? .87 : swatch.hovered ? 1.06 : 1
                    Behavior on scale { NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
                }
            }
        }
    }
    TextField {
        id: hexField
        objectName: "editorInkHex"
        width: parent.width
        height: 34
        text: editorPalette.hex
        selectByMouse: true
        horizontalAlignment: TextInput.AlignHCenter
        Accessible.name: Theme.tr("Hex colour", "HEX-код цвета")
        maximumLength: 7
        font.family: Theme.uiFont
        font.pixelSize: 13
        color: Theme.text
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentInk
        onEditingFinished: editorPalette.commitHex()
        background: Rectangle {
            radius: height / 2
            color: Theme.field
            border.width: hexField.activeFocus ? 1.5 : 1
            border.color: hexField.activeFocus ? Theme.accent : Theme.fieldHover
        }
    }
}
