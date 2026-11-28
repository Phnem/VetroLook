import QtQuick

// The same preview is used in the card and while it flies into the grid.
Item {
    id: paper
    required property int slot
    required property url thumbnail
    property real radius: 9
    property real rimAlpha: Theme.light ? .9 : .25
    property real shadowAlpha: 0
    property int decodeEdge: 256

    Repeater {
        model: paper.shadowAlpha > .01 ? 3 : 0
        Rectangle {
            required property int index
            readonly property int grow: index + 1
            x: -grow
            y: -grow + 1.5
            width: paper.width + 2 * grow
            height: paper.height + 2 * grow
            radius: paper.radius + grow
            color: Qt.rgba(0, 0, 0, (.09 - .02 * grow) * paper.shadowAlpha)
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: paper.radius
        color: Theme.light ? ["#ffffff", "#fce7a8", "#f7b7a8"][paper.slot]
                           : ["#3a3a3a", "#4a3f22", "#4a2c26"][paper.slot]
    }

    RoundedImage {
        id: preview
        anchors.fill: parent
        radius: paper.radius
        source: paper.thumbnail
        sourceSize: Qt.size(256, 256)
    }

    Loader {
        anchors.fill: parent
        active: paper.decodeEdge > 256 && paper.thumbnail.toString().length > 0
        sourceComponent: RoundedImage {
            radius: paper.radius
            source: paper.thumbnail
            sourceSize: Qt.size(paper.decodeEdge, paper.decodeEdge)
            visible: status === Image.Ready
        }
    }

    Icon {
        anchors.centerIn: parent
        name: "play"
        visible: preview.missingVideoCover
    }

    Rectangle {
        anchors.fill: parent
        radius: paper.radius
        color: "transparent"
        border.width: 1.5
        border.color: Qt.rgba(1, 1, 1, paper.rimAlpha)
    }
}
