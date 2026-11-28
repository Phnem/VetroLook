import QtQuick

// The dock's search. At rest a short pill; focused or holding a query it grows
// to the dock's full width on the islandWidth spring, and the dock moves its
// other controls aside. Typing follows Vetro Collection's Springy input: new
// letters drop in with a bounce, removed ones float up and fade where they
// stood, the caret glides on its own spring and stretches with speed, and the
// focus ring gains weight on the inputMorph spring.
FocusScope {
    id: pill
    property alias text: input.text
    property string placeholder: ""
    property real collapsedWidth: 180
    property real expandedWidth: 480
    readonly property bool expanded: input.activeFocus || input.text.length > 0
    readonly property alias input: input
    signal edited()
    signal accepted()
    signal leaveDown()

    function focusInput() {
        input.forceActiveFocus()
    }
    function clear() {
        input.clear()
        edited()
    }

    implicitHeight: 44
    width: widthSpring.value
    Accessible.role: Accessible.EditableText
    Accessible.name: placeholder

    Spring {
        id: widthSpring
        target: pill.expanded ? pill.expandedWidth : pill.collapsedWidth
        stiffness: Theme.islandWidth.stiffness
        dampingRatio: Theme.islandWidth.damping
        precision: 0.2
        Component.onCompleted: snap(target)
    }
    Spring {
        id: ring
        target: input.activeFocus ? 2 : 0
        stiffness: Theme.inputMorph.stiffness
        dampingRatio: Theme.inputMorph.damping
        precision: 0.01
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: hoverArea.containsMouse && !input.activeFocus ? Theme.fieldHover : Theme.field
        border.width: Math.max(0, ring.value)
        border.color: Theme.accent
    }
    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.IBeamCursor
        onPressed: mouse => {
            input.forceActiveFocus()
            mouse.accepted = false
        }
    }

    Icon {
        x: 15
        anchors.verticalCenter: parent.verticalCenter
        width: 18
        height: 18
        name: "search"
        color: input.activeFocus ? Theme.text : Theme.faint
    }

    Item {
        id: field
        x: 42
        width: parent.width - x - (clearButton.visible ? 40 : 16)
        height: parent.height
        clip: true

        TextInput {
            id: input
            objectName: "searchInput"
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            activeFocusOnTab: true
            color: springy.active ? "transparent" : Theme.text
            selectionColor: Theme.accent
            selectedTextColor: springy.active ? "transparent" : Theme.accentInk
            selectByMouse: true
            font.family: Theme.uiFont
            font.pixelSize: 14
            font.weight: Font.DemiBold
            cursorDelegate: Item {}
            Accessible.name: pill.placeholder

            property string previous: ""
            property var positions: []
            onTextEdited: {
                springy.edited(previous, text)
                previous = text
                pill.edited()
            }
            onTextChanged: {
                if (text !== previous) {
                    previous = text
                    springy.remember()
                }
            }
            onCursorPositionChanged: caret.touch()
            Keys.onEscapePressed: {
                if (text.length > 0)
                    pill.clear()
                pill.leaveDown()
            }
            Keys.onDownPressed: pill.leaveDown()
            onAccepted: pill.accepted()
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: input.text.length === 0
            text: pill.placeholder
            color: Theme.faint
            font: input.font
            elide: Text.ElideRight
            width: parent.width
        }

        // The mirror: the real field keeps input, selection and accessibility,
        // its letters are transparent and these are drawn in their place. A
        // query longer than the field scrolls, and then the plain text shows.
        Item {
            id: springy
            anchors.fill: input
            readonly property bool active: input.contentWidth <= input.width - 2
            visible: active
            property int freshStart: -1
            property int freshEnd: -1
            property int stamp: 0

            function remember() {
                const xs = []
                for (let i = 0; i <= input.text.length; ++i)
                    xs.push(input.positionToRectangle(i).x)
                input.positions = xs
            }
            function edited(before: string, after: string) {
                let start = 0
                while (start < before.length && start < after.length && before[start] === after[start])
                    ++start
                let tail = 0
                while (tail < before.length - start && tail < after.length - start
                       && before[before.length - 1 - tail] === after[after.length - 1 - tail])
                    ++tail
                const removed = before.substring(start, before.length - tail)
                const old = input.positions
                for (let i = 0; i < removed.length; ++i) {
                    const x = old.length > start + i ? old[start + i] : 0
                    ghost.createObject(springy, { x: x, text: removed[i] })
                }
                freshStart = start
                freshEnd = after.length - tail
                ++stamp
                remember()
            }

            Repeater {
                model: input.text.length
                Text {
                    id: letter
                    required property int index
                    text: input.text.charAt(index)
                    // contentWidth changes after the field lays the text out again.
                    x: input.text.length >= 0 && input.contentWidth >= 0 ? input.positionToRectangle(index).x : 0
                    height: input.height
                    verticalAlignment: Text.AlignVCenter
                    color: input.selectionStart <= index && index < input.selectionEnd
                           ? Theme.accentInk : Theme.text
                    font: input.font
                    transform: [
                        Scale { id: size; origin.x: letter.width / 2; origin.y: letter.height * .7 },
                        Rotation { id: tilt; origin.x: letter.width / 2; origin.y: letter.height * .7 },
                        Translate { id: lift }
                    ]

                    function fresh(): bool {
                        return index >= springy.freshStart && index < springy.freshEnd
                    }
                    Connections {
                        target: springy
                        function onStampChanged() {
                            if (letter.fresh())
                                dropping.restart()
                        }
                    }
                    Component.onCompleted: if (fresh()) dropping.restart()

                    // @keyframes drop of the reference: 0 %, 55 %, 80 %, 100 % of 500 ms.
                    SequentialAnimation {
                        id: dropping
                        ParallelAnimation {
                            NumberAnimation { target: lift; property: "y"; from: 14; to: -3; duration: 275; easing.type: Easing.OutCubic }
                            NumberAnimation { target: tilt; property: "angle"; from: -16; to: 4; duration: 275; easing.type: Easing.OutCubic }
                            NumberAnimation { target: size; properties: "xScale,yScale"; from: .5; to: 1.1; duration: 275; easing.type: Easing.OutCubic }
                            NumberAnimation { target: letter; property: "opacity"; from: 0; to: 1; duration: 275; easing.type: Easing.OutCubic }
                        }
                        ParallelAnimation {
                            NumberAnimation { target: lift; property: "y"; to: 1; duration: 125; easing.type: Easing.InOutSine }
                            NumberAnimation { target: tilt; property: "angle"; to: -1; duration: 125; easing.type: Easing.InOutSine }
                            NumberAnimation { target: size; properties: "xScale,yScale"; to: .98; duration: 125; easing.type: Easing.InOutSine }
                        }
                        ParallelAnimation {
                            NumberAnimation { target: lift; property: "y"; to: 0; duration: 100; easing.type: Easing.OutSine }
                            NumberAnimation { target: tilt; property: "angle"; to: 0; duration: 100; easing.type: Easing.OutSine }
                            NumberAnimation { target: size; properties: "xScale,yScale"; to: 1; duration: 100; easing.type: Easing.OutSine }
                        }
                    }
                }
            }

            Component {
                id: ghost
                Text {
                    id: gone
                    height: springy.height
                    verticalAlignment: Text.AlignVCenter
                    color: Theme.text
                    font: input.font
                    ParallelAnimation {
                        running: true
                        NumberAnimation { target: gone; property: "y"; to: -14; duration: 340; easing.type: Easing.OutCubic }
                        NumberAnimation { target: gone; property: "opacity"; to: 0; duration: 340; easing.type: Easing.OutCubic }
                        NumberAnimation { target: gone; property: "scale"; to: .8; duration: 340; easing.type: Easing.OutCubic }
                        onFinished: gone.destroy()
                    }
                }
            }
        }

        // The caret glides to its place and stretches while it moves fast. It
        // blinks only at rest: while typing it burns steadily.
        Rectangle {
            id: caret
            property real lastMove: 0
            function touch() {
                lastMove = Date.now()
                opacity = 1
            }
            visible: input.activeFocus && input.selectionStart === input.selectionEnd
            x: caretSpring.value - (width - 2) / 2
            y: (parent.height - height) / 2
            width: 2 + Math.min(6, Math.abs(caretSpring.velocity) / 260)
            height: 18
            radius: width / 2
            color: Theme.accent
            Spring {
                id: caretSpring
                target: input.cursorRectangle.x
                stiffness: Theme.inputCaret.stiffness
                dampingRatio: Theme.inputCaret.damping
                precision: 0.05
                Component.onCompleted: snap(target)
            }
            Timer {
                interval: 530
                repeat: true
                running: caret.visible
                onTriggered: {
                    if (caretSpring.moving || Date.now() - caret.lastMove < 500)
                        caret.opacity = 1
                    else
                        caret.opacity = caret.opacity > 0 ? 0 : 1
                }
            }
        }
    }

    IconButton {
        id: clearButton
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        width: 36
        height: 36
        visible: input.text.length > 0 && pill.width > pill.collapsedWidth + 40
        text: Theme.tr("Clear search", "Очистить поиск")
        glyph: "close"
        onClicked: {
            pill.clear()
            input.forceActiveFocus()
        }
    }
}
