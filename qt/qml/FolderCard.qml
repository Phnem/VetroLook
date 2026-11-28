import QtQuick
import QtQuick.Shapes

// Geometry from VAP FolderCard/FolderArt. Branding and previews come from Vetro Look.
Item {
    id: card
    required property string folderName
    required property string folderPath
    required property int fileCount
    required property var sheets
    property bool selected: false
    property real plateProgress: 0
    property bool hidePapers: false
    readonly property var poses: [[0, 0, -2], [-.18, .05, -9], [.18, .02, 7]]

    function paperRect(slot) {
        const pose = poses[slot]
        return Qt.rect(art.width * (.22 + pose[0]), art.height * (.035 + pose[1]),
                       art.width * .56, art.width * .56 / 1.6)
    }
    function paperBounds(slot, target) {
        const rect = paperRect(slot)
        const p = art.mapToItem(target, rect.x, rect.y)
        return Qt.rect(p.x, p.y, rect.width, rect.height)
    }

    Item {
        id: art
        width: parent.width
        height: width / 1.04
        readonly property real corner: width * .15
        readonly property color back: Theme.light ? "#38383d" : "#2c2c30"
        readonly property color rim: Qt.rgba(1, 1, 1, Theme.light ? .08 : .10)

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: parent.height * .86
            radius: art.corner
            color: art.back
            border.color: art.rim
        }

        Rectangle {
            x: parent.width * .06
            y: parent.height * .09
            width: parent.width * .38
            height: parent.height * .12
            topLeftRadius: art.width * .0875
            topRightRadius: topLeftRadius
            color: art.back
        }

        Repeater {
            model: [1, 2, 0].filter(slot => slot < card.sheets.length)
            FolderPaper {
                required property int modelData
                readonly property rect bounds: card.paperRect(modelData)
                x: bounds.x
                y: bounds.y
                width: bounds.width
                height: bounds.height
                rotation: card.poses[modelData][2]
                slot: modelData
                thumbnail: card.sheets[modelData].thumbnail
                opacity: card.hidePapers ? 0 : 1
            }
        }

        Item {
            id: plate
            anchors.bottom: parent.bottom
            width: parent.width
            height: parent.height * .66
            opacity: 1 - .12 * card.plateProgress
            transform: [
                Scale {
                    origin.y: plate.height
                    yScale: 1 - .34 * card.plateProgress
                },
                Rotation {
                    origin.x: plate.width / 2
                    origin.y: plate.height
                    axis.x: 1
                    axis.z: 0
                    angle: -52 * card.plateProgress
                }
            ]

            Shape {
                id: plateShape
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeWidth: 1
                    strokeColor: card.selected ? Theme.accent : art.rim
                    fillGradient: LinearGradient {
                        x2: plateShape.width
                        y2: plateShape.height
                        GradientStop { position: 0; color: "#212124" }
                        GradientStop { position: 1; color: "#161618" }
                    }
                    PathRectangle {
                        x: .5
                        y: .5
                        width: Math.max(0, plateShape.width - 1)
                        height: Math.max(0, plateShape.height - 1)
                        radius: art.corner
                    }
                }
            }

        }

        Text {
            x: 16
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 14
            text: "VETRO LOOK"
            color: Qt.rgba(1, 1, 1, .45)
            font.family: Theme.headingFont
            font.pixelSize: 11
            font.weight: Font.Bold
        }

        Rectangle {
            readonly property string sticker: {
                switch (card.folderName.toLowerCase()) {
                case "download": case "downloads": case "загрузки": return "download"
                case "camera": case "dcim": case "камера": return "camera"
                case "movies": case "video": case "videos": case "видео": return "play"
                case "screenshots": case "screen recordings": case "screenrecorder":
                case "скриншоты": return "image"
                case "documents": case "документы": return "text"
                default: return ""
                }
            }
            visible: sticker.length > 0
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 10
            width: art.width * .30
            height: width
            radius: 12
            rotation: 6
            color: "white"
            Icon {
                anchors.centerIn: parent
                width: parent.width * .58
                height: width
                name: parent.sticker
                color: "#1a1a1a"
            }
        }
    }

    Row {
        anchors.top: art.bottom
        anchors.topMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8
        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, card.width - counter.width - 8))
            text: card.folderName
            elide: Text.ElideRight
            color: card.selected ? Theme.accent : Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 15
            font.weight: Font.Medium
        }
        Rectangle {
            id: counter
            anchors.verticalCenter: parent.verticalCenter
            width: number.implicitWidth + 16
            height: number.implicitHeight + 4
            radius: height / 2
            color: Theme.shade(.08)
            Text {
                id: number
                anchors.centerIn: parent
                text: card.fileCount.toLocaleString(Qt.locale(), "f", 0)
                color: Theme.ink(.7)
                font.family: Theme.uiFont
                font.pixelSize: 12
                font.weight: Font.Medium
            }
        }
    }
}
