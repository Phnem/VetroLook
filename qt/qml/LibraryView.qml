import QtQuick
import VetroLook.Shell

// The photo grid under floating glass. Geometry follows docs/assets/library.webp.
FocusScope {
    id: library
    required property Window window
    required property ViewerSession session
    required property GalleryModel gallery

    readonly property int headerHeight: 176
    readonly property int margin: 24
    readonly property int gap: 20
    readonly property bool wide: width >= 1000
    property string focusedId: ""
    property bool resetting: false
    property bool menuOpen: false
    property int liveDelegates: 0

    function remember(id) {
        focusedId = id
    }

    // Selects the remembered photo again, wherever its row is now.
    function restoreFocus() {
        const row = gallery.rowOf(focusedId)
        grid.forceLayout()
        if (row >= 0) {
            grid.currentIndex = row
            grid.reveal()
        } else {
            grid.currentIndex = gallery.count > 0 ? 0 : -1
            grid.contentY = grid.originY - grid.topMargin
        }
        grid.forceActiveFocus()
    }

    Component.onCompleted: grid.forceActiveFocus()

    Shortcut {
        sequences: [StandardKey.Find]
        enabled: library.visible
        onActivated: searchInput.forceActiveFocus()
    }
    Shortcut {
        sequence: "/"
        enabled: library.visible && !searchInput.activeFocus
        onActivated: searchInput.forceActiveFocus()
    }
    Shortcut {
        sequence: "Escape"
        enabled: library.visible && library.menuOpen
        onActivated: library.menuOpen = false
    }

    Connections {
        target: library.gallery
        function onModelAboutToBeReset() {
            library.resetting = true
        }
        function onModelReset() {
            Qt.callLater(function() {
                const keepSearch = searchInput.activeFocus
                library.restoreFocus()
                library.resetting = false
                if (keepSearch)
                    searchInput.forceActiveFocus()
            })
        }
    }

    Item {
        id: content
        anchors.fill: parent

        Rectangle {
            anchors.fill: parent
            color: Theme.window
        }

        GridView {
            id: grid
            objectName: "galleryGrid"
            readonly property int columns: Math.max(1, Math.floor((library.width - 2 * library.margin + library.gap) / 200))
            readonly property int rowsPerPage: Math.max(1, Math.floor((height - library.headerHeight) / cellHeight))

            x: library.margin
            width: columns * cellWidth
            height: parent.height
            cellWidth: Math.floor((library.width - 2 * library.margin + library.gap) / columns)
            cellHeight: 168 + library.gap
            topMargin: library.headerHeight
            bottomMargin: library.margin - library.gap
            model: library.gallery
            focus: true
            reuseItems: true
            cacheBuffer: cellHeight * 2
            boundsBehavior: Flickable.StopAtBounds
            highlightFollowsCurrentItem: false

            // Scrolls the current row into the area below the glass header.
            function reveal() {
                if (currentIndex < 0)
                    return
                const top = originY + Math.floor(currentIndex / columns) * cellHeight
                if (top - contentY < library.headerHeight)
                    contentY = top - library.headerHeight
                else if (top + cellHeight - contentY > height)
                    contentY = top + cellHeight - height
            }
            function select(index) {
                if (count > 0)
                    currentIndex = Math.max(0, Math.min(count - 1, index))
            }
            function openCurrent() {
                if (currentIndex >= 0)
                    library.session.openRow(currentIndex)
            }

            onCurrentIndexChanged: {
                if (library.resetting)
                    return
                if (currentIndex >= 0)
                    library.focusedId = library.gallery.idAt(currentIndex)
                reveal()
            }
            onColumnsChanged: Qt.callLater(reveal)

            Keys.onPressed: event => {
                const page = columns * rowsPerPage
                switch (event.key) {
                case Qt.Key_Home: select(0); break
                case Qt.Key_End: select(count - 1); break
                case Qt.Key_PageUp: select(currentIndex - page); break
                case Qt.Key_PageDown: select(currentIndex + page); break
                case Qt.Key_Return:
                case Qt.Key_Enter:
                case Qt.Key_Space: openCurrent(); break
                default: return
                }
                event.accepted = true
            }

            delegate: Item {
                id: cell
                required property int index
                required property string assetId
                required property string name
                required property url thumbnail
                width: grid.cellWidth
                height: grid.cellHeight
                Accessible.role: Accessible.ListItem
                Accessible.name: name
                Component.onCompleted: library.liveDelegates++
                Component.onDestruction: library.liveDelegates--

                Rectangle {
                    width: tile.width
                    height: tile.height
                    radius: tile.radius
                    color: Theme.card
                }
                RoundedImage {
                    id: tile
                    width: cell.width - library.gap
                    height: cell.height - library.gap
                    source: cell.thumbnail
                    sourceSize: Qt.size(384, 336)
                }
                Rectangle {
                    width: tile.width
                    height: tile.height
                    radius: tile.radius
                    color: "transparent"
                    border.width: 2
                    border.color: Theme.accent
                    visible: cell.GridView.isCurrentItem && grid.activeFocus
                }
                MouseArea {
                    width: tile.width
                    height: tile.height
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        grid.forceActiveFocus()
                        grid.currentIndex = cell.index
                        library.session.open(cell.assetId)
                    }
                }
            }
        }

        Text {
            anchors.centerIn: parent
            visible: library.gallery.count === 0
            text: qsTr("No photos found")
            color: Theme.dim
            font.family: Theme.uiFont
            font.pixelSize: 15
            font.weight: Font.DemiBold
        }
    }

    FrostBackdrop {
        id: frost
        anchors.fill: parent
        content: content
        active: library.visible
    }

    // Moves the window, and keeps clicks off the tiles scrolled under the header.
    MouseArea {
        width: parent.width
        height: library.headerHeight - 14
        onPressed: library.window.startSystemMove()
        onDoubleClicked: windowActions.toggleMaximized()
    }

    GlassPanel {
        id: brand
        objectName: "brandPanel"
        frost: frost
        x: 14
        y: 8
        width: 390
        height: 86
        radius: 30

        MouseArea {
            anchors.fill: parent
            onPressed: library.window.startSystemMove()
        }
        IconButton {
            x: 12
            y: 16
            text: qsTr("Menu")
            glyph: "menu"
            ink: Theme.accent
            onClicked: library.menuOpen = !library.menuOpen
        }
        IconButton {
            x: 59
            y: 16
            text: qsTr("Back")
            glyph: "chevronLeft"
            enabled: false
        }
        Text {
            x: 102
            y: 16
            width: parent.width - x - 20
            elide: Text.ElideRight
            text: qsTr("Landscapes")
            color: Theme.text
            font.family: Theme.headingFont
            font.pixelSize: 30
            font.weight: Font.Bold
        }
        Text {
            x: 102
            y: 59
            text: qsTr("%L1 photos").arg(library.gallery.count)
            color: Theme.dim
            font.family: Theme.uiFont
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
    }

    WindowActions {
        id: windowActions
        frost: frost
        window: library.window
        x: library.width - width - 14
        y: 14
    }

    GlassPanel {
        id: modes
        objectName: "modesPanel"
        frost: frost
        x: library.margin
        y: 106
        width: 240
        height: 44

        Row {
            anchors.centerIn: parent
            spacing: 4
            LabelButton { width: 114; text: qsTr("Folders"); glyph: "folder"; enabled: false }
            LabelButton { width: 114; text: qsTr("Photos"); glyph: "grid"; selected: true }
        }
    }

    GlassPanel {
        id: search
        objectName: "searchPanel"
        frost: frost
        x: modes.x + modes.width + 12
        y: 106
        width: (library.wide ? scope.x : tools.x) - 10 - x
        height: 44

        Rectangle {
            anchors.fill: parent
            radius: search.radius
            color: "transparent"
            border.width: 1.5
            border.color: Theme.text
            visible: searchInput.activeFocus
        }
        Icon {
            x: 15
            anchors.verticalCenter: parent.verticalCenter
            name: "search"
            color: Theme.dim
        }
        TextInput {
            id: searchInput
            objectName: "searchInput"
            x: 44
            width: parent.width - x - 16
            anchors.verticalCenter: parent.verticalCenter
            clip: true
            activeFocusOnTab: true
            color: Theme.text
            selectionColor: Theme.accent
            font.family: Theme.uiFont
            font.pixelSize: 13
            font.weight: Font.DemiBold
            Accessible.name: qsTr("Search photos")
            onTextEdited: searchDelay.restart()
            Keys.onEscapePressed: {
                if (text.length > 0) {
                    clear()
                    searchDelay.stop()
                    library.gallery.filter = ""
                } else {
                    grid.forceActiveFocus()
                }
            }
            Keys.onDownPressed: grid.forceActiveFocus()
            onAccepted: {
                searchDelay.stop()
                library.gallery.filter = text
                grid.forceActiveFocus()
            }

            Text {
                visible: searchInput.text.length === 0
                text: qsTr("Search photos…")
                color: Theme.faint
                font: searchInput.font
            }
        }
        Timer {
            id: searchDelay
            interval: 150
            onTriggered: library.gallery.filter = searchInput.text
        }
    }

    GlassPanel {
        id: scope
        objectName: "scopePanel"
        frost: frost
        visible: library.wide
        x: tools.x - width - 12
        y: 106
        width: 178
        height: 44

        LabelButton {
            anchors.fill: parent
            anchors.margins: 4
            text: qsTr("Current folder  ›")
            enabled: false
        }
    }

    GlassPanel {
        id: tools
        objectName: "toolsPanel"
        frost: frost
        x: library.width - width - library.margin
        y: 106
        width: 132
        height: 44

        Row {
            anchors.centerIn: parent
            IconButton { text: qsTr("Refresh"); glyph: "rotate"; enabled: false }
            IconButton { text: qsTr("Sort"); glyph: "sort"; enabled: false }
            IconButton { text: qsTr("Filter"); glyph: "filter"; enabled: false }
        }
    }

    MouseArea {
        anchors.fill: parent
        visible: library.menuOpen
        onClicked: library.menuOpen = false
    }

    GlassPanel {
        objectName: "themeMenu"
        frost: frost
        visible: library.menuOpen
        x: 24
        y: 98
        width: 220
        height: 78
        radius: 20

        Text {
            x: 16
            y: 10
            text: qsTr("Theme")
            color: Theme.dim
            font.family: Theme.uiFont
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
        Row {
            x: 8
            y: 34
            spacing: 4
            LabelButton {
                width: 100
                text: qsTr("Dark")
                selected: !Theme.light
                onClicked: Theme.light = false
            }
            LabelButton {
                width: 100
                text: qsTr("Light")
                selected: Theme.light
                onClicked: Theme.light = true
            }
        }
    }
}
