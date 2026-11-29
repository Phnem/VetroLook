import QtQuick
import VetroLook.Shell

// The library: photos or folders edge to edge, a quiet top with only the menu
// and the window controls, and one dock at the bottom holding the view
// switch, the search, sorting and filters.
FocusScope {
    id: library
    required property Window window
    required property ViewerSession session
    required property GalleryModel gallery
    required property FolderModel folders

    readonly property int margin: 24
    readonly property int gap: 16
    readonly property int topInset: 76
    readonly property int bottomInset: 104
    // 0 photos of the whole library, 1 folders (and the photos of one folder).
    property int viewMode: 0
    readonly property bool insideFolder: gallery.folder.length > 0
    readonly property bool showFolders: viewMode === 1 && !insideFolder
    property string focusedId: ""
    property bool resetting: false
    property string openMenu: ""   // "", "sort", "filter"
    property bool startSideOpen: false
    property bool sideOpen: startSideOpen
    readonly property bool menuOpen: sideOpen
    property int liveDelegates: 0
    property string liftedPhotoId: ""
    signal photoRequested(string assetId)

    function photoTile(id, relativeTo, reveal) {
        const row = gallery.rowOf(id)
        if (row < 0 || showFolders)
            return Qt.rect(0, 0, 0, 0)
        if (reveal) {
            grid.currentIndex = row
            grid.reveal()
        }
        grid.forceLayout()
        const card = grid.itemAtIndex(row)
        if (!card)
            return Qt.rect(0, 0, 0, 0)
        const point = card.mapToItem(relativeTo, 0, 0)
        if (point.y + card.tileHeight <= 0 || point.y >= height)
            return Qt.rect(0, 0, 0, 0)
        return Qt.rect(point.x, point.y, card.tileWidth, card.tileHeight)
    }

    function remember(id) {
        focusedId = id
    }

    // Selects the remembered photo again, wherever its row is now.
    function restoreFocus() {
        if (morph.active)
            return
        const row = gallery.rowOf(focusedId)
        grid.forceLayout()
        if (row >= 0) {
            grid.currentIndex = row
            grid.reveal()
        } else {
            grid.currentIndex = gallery.count > 0 ? 0 : -1
            grid.contentY = grid.originY - grid.topMargin
        }
        if (!showFolders)
            grid.forceActiveFocus()
    }
    function setViewMode(mode) {
        openMenu = ""
        if (mode === 1)
            gallery.favouritesOnly = false
        morph.reset()
        viewMode = mode
        gallery.folder = ""
        if (mode === 1)
            folderGrid.forceActiveFocus()
        else
            grid.forceActiveFocus()
    }
    Connections {
        target: library.gallery
        function onFavouritesChanged() {
            if (library.gallery.favouritesOnly && (library.viewMode !== 0 || library.insideFolder))
                library.setViewMode(0)
        }
    }
    function openFolder(card) {
        if (morph.active)
            return
        openMenu = ""
        morph.enter(card)
    }
    function leaveFolder() {
        if (morph.phase === "open") {
            morph.leave()
        } else {
            const crumbs = libraryControl.breadcrumbs(gallery.folder)
            const parent = crumbs.length > 1 ? crumbs[crumbs.length - 2].path : gallery.rootFolder
            browseFolder(parent)
        }
    }
    function browseFolder(path) {
        if (path.length === 0)
            return
        const relative = libraryControl.relativeFolder(gallery.rootFolder, path)
        if (relative === ".." || relative.startsWith("../") || relative === path) {
            libraryControl.browseLibrary(path)
            return
        }
        search.dismiss()
        gallery.favouritesOnly = false
        setViewMode(0)
        gallery.folder = relative === "." || relative.length === 0 ? "" : path
        grid.positionViewAtBeginning()
    }
    function toggleMenu(name) {
        if (morph.active)
            return
        openMenu = openMenu === name ? "" : name
    }

    Component.onCompleted: grid.forceActiveFocus()

    Shortcut {
        sequences: [StandardKey.Find]
        enabled: library.visible
        onActivated: search.focusInput()
    }
    Shortcut {
        sequence: "/"
        enabled: library.visible && !search.input.activeFocus
        onActivated: search.focusInput()
    }
    Shortcut {
        sequence: "Escape"
        enabled: library.visible && (library.openMenu.length > 0 || library.sideOpen)
        onActivated: {
            library.openMenu = ""
            library.sideOpen = false
        }
    }
    Shortcut {
        sequences: ["Backspace", "Escape"]
        enabled: library.visible && library.insideFolder && !morph.active && !search.input.activeFocus
                 && library.openMenu.length === 0 && !library.sideOpen
        onActivated: library.leaveFolder()
    }

    Connections {
        target: library.gallery
        function onModelAboutToBeReset() {
            library.resetting = true
        }
        function onModelReset() {
            Qt.callLater(function() {
                const keepSearch = search.input.activeFocus
                library.restoreFocus()
                library.resetting = false
                if (keepSearch)
                    search.focusInput()
            })
        }
    }

    // ------------------------------------------------------------ content --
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
            readonly property int rowsPerPage: Math.max(1, Math.floor((height - library.topInset - library.bottomInset) / cellHeight))

            visible: !library.showFolders
            z: 1
            enabled: !morph.active
            opacity: library.insideFolder && morph.phase !== "closed" ? morph.folderOpacity : 1
            transform: Scale {
                origin.x: morph.pivot.x - grid.x
                origin.y: morph.pivot.y - grid.y
                xScale: morph.folderScale
                yScale: morph.folderScale
            }
            x: library.margin
            width: columns * cellWidth
            height: parent.height
            cellWidth: Math.floor((library.width - 2 * library.margin + library.gap) / columns)
            cellHeight: 168 + library.gap
            topMargin: library.topInset
            bottomMargin: library.bottomInset
            model: library.gallery
            focus: !library.showFolders
            reuseItems: true
            cacheBuffer: cellHeight * 2
            boundsBehavior: Flickable.StopAtBounds
            highlightFollowsCurrentItem: false

            // Scrolls the current row into the band between top bar and dock.
            function reveal() {
                if (currentIndex < 0)
                    return
                const top = originY + Math.floor(currentIndex / columns) * cellHeight
                if (top - contentY < library.topInset)
                    contentY = top - library.topInset
                else if (top + cellHeight - contentY > height - library.bottomInset)
                    contentY = top + cellHeight - height + library.bottomInset
            }
            function select(index) {
                if (count > 0)
                    currentIndex = Math.max(0, Math.min(count - 1, index))
            }
            function openCurrent() {
                if (currentIndex >= 0)
                    library.photoRequested(library.gallery.idAt(currentIndex))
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
                readonly property real tileWidth: tile.width
                readonly property real tileHeight: tile.height
                opacity: morph.hidesTarget(assetId) || library.liftedPhotoId === assetId ? 0 : 1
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
                    radius: library.insideFolder ? 16 : 14
                    source: cell.thumbnail
                    sourceSize: Qt.size(384, 336)
                }
                Icon {
                    anchors.centerIn: tile
                    name: "play"
                    visible: tile.missingVideoCover
                }
                Rectangle {
                    width: tile.width
                    height: tile.height
                    radius: tile.radius
                    color: "transparent"
                    border.width: 3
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
                        library.photoRequested(cell.assetId)
                    }
                }
            }
        }

        GridView {
            id: folderGrid
            objectName: "folderGrid"
            readonly property int columns: Math.max(1, Math.floor((library.width - 2 * library.margin + library.gap) / 240))
            visible: library.showFolders || morph.active
            enabled: library.showFolders && !morph.active
            opacity: morph.homeOpacity
            x: library.margin
            width: columns * cellWidth
            height: parent.height
            cellWidth: Math.floor((library.width - 2 * library.margin + library.gap) / columns)
            cellHeight: (cellWidth - library.gap) / 1.04 + 28 + library.gap
            topMargin: library.topInset
            bottomMargin: library.bottomInset
            model: library.folders
            focus: library.showFolders
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationEnabled: true

            function openCurrent() {
                if (currentItem)
                    library.openFolder(currentItem)
            }
            Keys.onReturnPressed: openCurrent()
            Keys.onEnterPressed: openCurrent()
            Keys.onSpacePressed: openCurrent()

            delegate: FolderCard {
                id: folderCell
                required property int index
                required property string path
                required property string name
                required property int photoCount
                required property var papers
                folderName: name
                folderPath: path
                fileCount: photoCount
                sheets: papers
                width: folderGrid.cellWidth - library.gap
                height: folderGrid.cellHeight - library.gap
                selected: GridView.isCurrentItem && folderGrid.activeFocus && !morph.active
                plateProgress: morph.path === path ? morph.plateProgress : 0
                hidePapers: morph.path === path && morph.progress > .001
                Accessible.role: Accessible.ListItem
                Accessible.name: folderName
                Accessible.description: Theme.tr("%1 photos", "%1 фото").arg(fileCount)

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        folderGrid.currentIndex = folderCell.index
                        library.openFolder(folderCell)
                    }
                }
            }
        }

        FolderMorph {
            id: morph
            anchors.fill: parent
            z: 2
            photoGrid: grid
            folderGrid: folderGrid
            gallery: library.gallery
            folders: library.folders
            onFolderEntered: grid.forceActiveFocus()
            onFolderLeft: folderGrid.forceActiveFocus()
        }

        PinchHandler {
            target: null
            enabled: library.insideFolder && (morph.phase === "open" || morph.phase === "scrubbing")
            onActiveChanged: {
                if (active)
                    morph.beginScrub()
                else
                    Qt.callLater(morph.endScrub, false)
            }
            onScaleChanged: _ => morph.scrub(activeScale, Date.now())
            onCanceled: _ => morph.endScrub(true)
        }

        Column {
            anchors.centerIn: parent
            z: 3
            spacing: 8
            visible: !morph.active && (library.showFolders ? library.folders.count === 0 : library.gallery.count === 0)
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: library.gallery.scanning ? Theme.tr("Looking for photos…", "Ищем фотографии…")
                    : search.text.length > 0 ? Theme.tr("Nothing matches the search", "По запросу ничего не нашлось")
                    : library.gallery.filtersActive ? Theme.tr("No photos pass the filters", "Под фильтры не подходит ни одно фото")
                    : Theme.tr("No photos found", "Фотографии не найдены")
                color: Theme.dim
                font.family: Theme.uiFont
                font.pixelSize: 16
                font.weight: Font.Bold
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: library.gallery.filtersActive && !library.gallery.scanning
                text: Theme.tr("Reset filters", "Сбросить фильтры")
                color: Theme.accent
                font.family: Theme.uiFont
                font.pixelSize: 13
                font.weight: Font.Bold
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    cursorShape: Qt.PointingHandCursor
                    onClicked: library.gallery.clearFilters()
                }
            }
        }
    }

    FrostBackdrop {
        id: frost
        anchors.fill: parent
        content: content
        active: library.visible
    }

    // Moves the window, and keeps clicks off the tiles scrolled under the top.
    MouseArea {
        width: parent.width
        height: 64
        onPressed: library.window.startSystemMove()
        onDoubleClicked: windowActions.toggleMaximized()
    }

    // ---------------------------------------------------------------- top --
    GlassPanel {
        frost: frost
        x: menuButton.x
        y: menuButton.y
        width: menuButton.width
        height: menuButton.height
        radius: height / 2
    }
    DockButton {
        id: menuButton
        objectName: "menuButton"
        x: 16
        y: 14
        glyph: "menu"
        glassBacked: true
        text: Theme.tr("Menu", "Меню")
        active: library.sideOpen
        onClicked: {
            library.openMenu = ""
            library.sideOpen = !library.sideOpen
        }
    }

    // Inside a folder: the way back, next to the menu.
    GlassPanel {
        id: backChip
        frost: frost
        objectName: "folderChip"
        visible: opacity > 0.01
        opacity: Math.max(0, Math.min(1, chipSpring.value)) * (morph.phase === "closed" ? 1 : morph.folderOpacity)
        x: menuButton.x + menuButton.width + 10 - 12 * (1 - chipSpring.value)
        y: menuButton.y
        height: 44
        width: Math.min(library.width - x - windowActions.width - 40, chipRow.implicitWidth + 30)
        radius: 22
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: chipArea.containsMouse ? Theme.hover : "transparent"
        }
        Spring {
            id: chipSpring
            target: library.insideFolder ? 1 : 0
            stiffness: Theme.menuPop.stiffness
            dampingRatio: Theme.menuPop.damping
            Component.onCompleted: snap(target)
        }
        Row {
            id: chipRow
            anchors.verticalCenter: parent.verticalCenter
            x: 12
            spacing: 6
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 18
                name: "chevronLeft"
                color: Theme.text
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, Math.max(40, library.width - 420))
                text: library.gallery.folderName
                elide: Text.ElideRight
                color: Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 14
                font.weight: Font.Bold
            }
        }
        MouseArea {
            id: chipArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: library.leaveFolder()
        }
    }

    WindowActions {
        id: windowActions
        frost: frost
        window: library.window
        x: library.width - width - 16
        y: 14
    }

    // --------------------------------------------------------------- dock --
    MouseArea {
        anchors.fill: parent
        visible: library.openMenu.length > 0
        onClicked: library.openMenu = ""
        onWheel: wheel => library.openMenu = ""
    }

    GlassPanel {
        id: dock
        objectName: "libraryDock"
        frost: frost
        readonly property real inset: 8
        readonly property real spacing: 8
        readonly property real collapsedSearch: Math.max(140, Math.min(240, library.width - 48 - 2 * inset
                                                                       - viewSwitch.width - 2 * 44 - 3 * spacing))
        width: inset * 2 + viewSwitch.width + collapsedSearch + 2 * 44 + spacing * 3
        height: 60
        x: Math.round((library.width - width) / 2)
        y: library.height - height - 22
        radius: height / 2

        // How far the search has grown: 0 at rest, 1 across the dock.
        readonly property real grown: search.expandedWidth > search.collapsedWidth
            ? Math.max(0, (search.width - search.collapsedWidth) / (search.expandedWidth - search.collapsedWidth))
            : 0
        readonly property real fade: Math.min(1, grown * 1.6)

        SegmentedSlider {
            id: viewSwitch
            objectName: "viewSwitch"
            x: dock.inset - 24 * Math.min(1, dock.grown)
            anchors.verticalCenter: parent.verticalCenter
            opacity: 1 - dock.fade
            visible: opacity > 0.01
            enabled: dock.grown < .5
            segmentWidth: 100
            options: [{ text: Theme.tr("Photos", "Фото"), glyph: "grid" },
                      { text: Theme.tr("Folders", "Папки"), glyph: "folder" }]
            currentIndex: library.viewMode
            onActivated: index => library.setViewMode(index)
        }

        SearchPill {
            id: search
            objectName: "searchPill"
            readonly property real restX: dock.inset + viewSwitch.width + dock.spacing
            x: restX + (dock.inset - restX) * Math.min(1, dock.grown)
            anchors.verticalCenter: parent.verticalCenter
            collapsedWidth: dock.collapsedSearch
            expandedWidth: dock.width - dock.inset * 2
            placeholder: library.showFolders ? Theme.tr("Search folders…", "Поиск папок…")
                                             : Theme.tr("Search photos…", "Поиск по фото…")
            onEdited: searchDelay.restart()
            onDismissed: {
                searchDelay.stop()
                library.gallery.filter = ""
                if (library.showFolders)
                    folderGrid.forceActiveFocus()
                else
                    grid.forceActiveFocus()
            }
            onAccepted: {
                searchDelay.stop()
                library.gallery.filter = text
                if (library.showFolders)
                    folderGrid.forceActiveFocus()
                else
                    grid.forceActiveFocus()
            }
            onLeaveDown: {
                if (library.showFolders)
                    folderGrid.forceActiveFocus()
                else
                    grid.forceActiveFocus()
            }
            Connections {
                target: search.input
                function onActiveFocusChanged() {
                    if (search.input.activeFocus)
                        library.openMenu = ""
                }
            }
            Timer {
                id: searchDelay
                interval: 160
                onTriggered: library.gallery.filter = search.text
            }
        }

        DockButton {
            id: sortButton
            objectName: "sortButton"
            x: dock.width - dock.inset - 2 * 44 - dock.spacing + 24 * Math.min(1, dock.grown)
            anchors.verticalCenter: parent.verticalCenter
            opacity: 1 - dock.fade
            visible: opacity > 0.01
            enabled: dock.grown < .5
            glyph: "sort"
            text: Theme.tr("Sort", "Сортировка")
            active: library.openMenu === "sort"
            marked: !(library.gallery.sortField === GalleryModel.ByDate && library.gallery.sortDescending)
            onClicked: library.toggleMenu("sort")
        }
        DockButton {
            id: filterButton
            objectName: "filterButton"
            x: dock.width - dock.inset - 44 + 24 * Math.min(1, dock.grown)
            anchors.verticalCenter: parent.verticalCenter
            opacity: 1 - dock.fade
            visible: opacity > 0.01
            enabled: dock.grown < .5
            glyph: "filter"
            text: Theme.tr("Filters", "Фильтры")
            active: library.openMenu === "filter"
            marked: library.gallery.filtersActive
            onClicked: library.toggleMenu("filter")
        }
    }

    // The count, shown while the grid scrolls.
    Text {
        anchors.horizontalCenter: dock.horizontalCenter
        y: dock.y - 26
        visible: !library.showFolders && library.gallery.count > 0 && library.openMenu.length === 0
        opacity: grid.moving || library.gallery.scanning ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 220 } }
        text: (library.gallery.count === library.gallery.total
               ? Theme.tr("%1 photos", "%1 фото").arg(library.gallery.count.toLocaleString(Qt.locale(), "f", 0))
               : Theme.tr("%1 of %2 photos", "%1 из %2 фото").arg(library.gallery.count.toLocaleString(Qt.locale(), "f", 0))
                                                          .arg(library.gallery.total.toLocaleString(Qt.locale(), "f", 0)))
              + (library.gallery.scanning ? Theme.tr("  ·  scanning", "  ·  ищем ещё") : "")
        color: Theme.dim
        style: Text.Outline
        styleColor: Theme.window
        font.family: Theme.uiFont
        font.pixelSize: 12
        font.weight: Font.Bold
    }

    // ------------------------------------------------------ menu contents --
    component MenuRow: Item {
        id: row
        property string glyph: ""
        property string label: ""
        property string detail: ""
        property bool checked: false
        property string trailing: ""
        signal activated()
        width: parent ? parent.width : 240
        height: 52
        Accessible.role: Accessible.MenuItem
        Accessible.name: label

        Rectangle {
            anchors.fill: parent
            radius: 16
            color: row.checked ? Theme.accent : rowArea.pressed ? Theme.press : rowArea.containsMouse ? Theme.hover : "transparent"
            Behavior on color { ColorAnimation { duration: 120 } }
        }
        Icon {
            x: 14
            anchors.verticalCenter: parent.verticalCenter
            visible: row.glyph.length > 0
            width: 20
            height: 20
            name: row.glyph
            color: row.checked ? Theme.accentInk : Theme.text
        }
        Column {
            x: row.glyph.length > 0 ? 46 : 16
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - x - 44
            Text {
                width: parent.width
                text: row.label
                elide: Text.ElideRight
                color: row.checked ? Theme.accentInk : Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 14
                font.weight: Font.Bold
            }
            Text {
                visible: row.detail.length > 0
                width: parent.width
                text: row.detail
                elide: Text.ElideRight
                color: row.checked ? Qt.rgba(1, 1, 1, .82) : Theme.dim
                font.family: Theme.uiFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }
        Icon {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            visible: row.trailing.length > 0
            width: 18
            height: 18
            name: row.trailing
            color: row.checked ? Theme.accentInk : Theme.dim
        }
        MouseArea {
            id: rowArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: row.activated()
        }
    }

    component SectionTitle: Text {
        width: parent ? parent.width : 200
        leftPadding: 8
        topPadding: 6
        bottomPadding: 2
        color: Theme.dim
        font.family: Theme.uiFont
        font.pixelSize: 11
        font.weight: Font.Bold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: .6
    }

    component Chip: Rectangle {
        id: chip
        property string label: ""
        property bool checked: false
        signal activated()
        width: chipText.implicitWidth + 28
        height: 34
        radius: 17
        color: checked ? Theme.accent : chipArea.containsMouse ? Theme.fieldHover : Theme.field
        Behavior on color { ColorAnimation { duration: 120 } }
        Accessible.role: Accessible.CheckBox
        Accessible.name: label
        Accessible.checked: checked
        Text {
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            color: chip.checked ? Theme.accentInk : Theme.text
            font.family: Theme.uiFont
            font.pixelSize: 13
            font.weight: Font.Bold
        }
        MouseArea {
            id: chipArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: chip.activated()
        }
    }

    Popover {
        id: sortMenu
        frost: frost
        objectName: "sortMenu"
        open: library.openMenu === "sort"
        width: 292
        height: sortColumn.implicitHeight + padding * 2
        x: Math.min(library.width - width - 12, dock.x + sortButton.x + sortButton.width / 2 - width / 2)
        y: dock.y - height - 12
        originX: dock.x + sortButton.x + sortButton.width / 2 - x
        originY: height + 12
        onDismissed: library.openMenu = ""

        Column {
            id: sortColumn
            width: sortMenu.width - sortMenu.padding * 2
            spacing: 2
            SectionTitle { text: Theme.tr("Sort by", "Сортировка") }
            MenuRow {
                glyph: "text"
                label: Theme.tr("Name", "Имя")
                checked: library.gallery.sortField === GalleryModel.ByName
                detail: checked && library.gallery.sortDescending ? Theme.tr("Z to A", "От Я до А") : Theme.tr("A to Z", "От А до Я")
                trailing: checked ? (library.gallery.sortDescending ? "arrowDown" : "arrowUp") : ""
                onActivated: library.gallery.sortBy(GalleryModel.ByName)
            }
            MenuRow {
                glyph: "calendar"
                label: Theme.tr("Date", "Дата")
                checked: library.gallery.sortField === GalleryModel.ByDate
                detail: !checked || library.gallery.sortDescending ? Theme.tr("Newest first", "Сначала новые")
                                                                   : Theme.tr("Oldest first", "Сначала старые")
                trailing: checked ? (library.gallery.sortDescending ? "arrowDown" : "arrowUp") : ""
                onActivated: library.gallery.sortBy(GalleryModel.ByDate)
            }
            MenuRow {
                glyph: "layers"
                label: Theme.tr("Size", "Размер")
                checked: library.gallery.sortField === GalleryModel.BySize
                detail: !checked || library.gallery.sortDescending ? Theme.tr("Largest first", "Сначала крупные")
                                                                   : Theme.tr("Smallest first", "Сначала мелкие")
                trailing: checked ? (library.gallery.sortDescending ? "arrowDown" : "arrowUp") : ""
                onActivated: library.gallery.sortBy(GalleryModel.BySize)
            }
            Text {
                width: parent.width
                leftPadding: 8
                topPadding: 6
                bottomPadding: 4
                wrapMode: Text.WordWrap
                text: Theme.tr("Press the active order again to reverse it.",
                               "Повторное нажатие меняет направление.")
                color: Theme.faint
                font.family: Theme.uiFont
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
        }
    }

    Popover {
        id: filterMenu
        frost: frost
        objectName: "filterMenu"
        open: library.openMenu === "filter"
        width: 340
        height: Math.min(library.height - 120, filterColumn.implicitHeight + padding * 2)
        x: Math.min(library.width - width - 12, dock.x + filterButton.x + filterButton.width / 2 - width / 2)
        y: dock.y - height - 12
        originX: dock.x + filterButton.x + filterButton.width / 2 - x
        originY: height + 12
        onDismissed: library.openMenu = ""

        Flickable {
            width: filterMenu.width - filterMenu.padding * 2
            height: filterMenu.height - filterMenu.padding * 2
            contentHeight: filterColumn.implicitHeight
            clip: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: filterColumn
                width: parent.width
                spacing: 6

                SectionTitle { text: Theme.tr("Search in", "Где искать") }
                SegmentedSlider {
                    x: 4
                    enabled: library.insideFolder
                    opacity: enabled ? 1 : .45
                    segmentWidth: (filterColumn.width - 16) / 3
                    stretch: 12
                    options: [{ text: Theme.tr("Folder", "Папка") },
                              { text: Theme.tr("Subfolders", "Вложенные") },
                              { text: Theme.tr("Everywhere", "Везде") }]
                    currentIndex: library.gallery.scope
                    onActivated: index => library.gallery.scope = index
                }
                Text {
                    visible: !library.insideFolder
                    width: parent.width
                    leftPadding: 8
                    wrapMode: Text.WordWrap
                    text: Theme.tr("Open a folder to narrow the search to it.",
                                   "Откройте папку, чтобы искать только в ней.")
                    color: Theme.faint
                    font.family: Theme.uiFont
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }

                SectionTitle {
                    visible: library.gallery.availableTypes.length > 1
                    text: Theme.tr("Type", "Тип")
                }
                Flow {
                    visible: library.gallery.availableTypes.length > 1
                    x: 4
                    width: parent.width - 8
                    spacing: 6
                    Repeater {
                        model: library.gallery.availableTypes
                        Chip {
                            required property string modelData
                            label: modelData.toUpperCase()
                            checked: library.gallery.types.indexOf(modelData) >= 0
                            onActivated: library.gallery.toggleType(modelData)
                        }
                    }
                }

                SectionTitle { text: Theme.tr("Size", "Размер") }
                Flow {
                    id: sizes
                    readonly property real mb: 1024 * 1024
                    x: 4
                    width: parent.width - 8
                    spacing: 6
                    Chip {
                        label: Theme.tr("Any", "Любой")
                        checked: library.gallery.minimumSize === 0 && library.gallery.maximumSize < 0
                        onActivated: { library.gallery.minimumSize = 0; library.gallery.maximumSize = -1 }
                    }
                    Chip {
                        label: Theme.tr("Under 1 MB", "До 1 МБ")
                        checked: library.gallery.minimumSize === 0 && library.gallery.maximumSize === sizes.mb
                        onActivated: { library.gallery.minimumSize = 0; library.gallery.maximumSize = sizes.mb }
                    }
                    Chip {
                        label: Theme.tr("1–10 MB", "1–10 МБ")
                        checked: library.gallery.minimumSize === sizes.mb && library.gallery.maximumSize === 10 * sizes.mb
                        onActivated: { library.gallery.minimumSize = sizes.mb; library.gallery.maximumSize = 10 * sizes.mb }
                    }
                    Chip {
                        label: Theme.tr("Over 10 MB", "Больше 10 МБ")
                        checked: library.gallery.minimumSize === 10 * sizes.mb && library.gallery.maximumSize < 0
                        onActivated: { library.gallery.minimumSize = 10 * sizes.mb; library.gallery.maximumSize = -1 }
                    }
                }

                SectionTitle { text: Theme.tr("Smart Gallery", "Умная галерея") }
                Text {
                    width: parent.width
                    leftPadding: 8
                    rightPadding: 8
                    wrapMode: Text.WordWrap
                    text: library.gallery.smartStatus.length > 0 ? library.gallery.smartStatus
                          : Theme.tr("Sorting by content needs a real photo library.",
                                     "Сортировке по содержимому нужна настоящая библиотека.")
                    color: Theme.faint
                    font.family: Theme.uiFont
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
                Repeater {
                    model: [{ cls: 1, en: "Hide screenshots", ru: "Скрыть скриншоты" },
                            { cls: 2, en: "Hide documents and scans", ru: "Скрыть документы и сканы" },
                            { cls: 3, en: "Hide icons and interface images", ru: "Скрыть иконки и элементы интерфейса" },
                            { cls: 4, en: "Hide artwork", ru: "Скрыть рисунки" },
                            { cls: 5, en: "Hide other images", ru: "Скрыть прочие картинки" }]
                    Item {
                        id: smartRow
                        required property var modelData
                        readonly property bool hidden: (library.gallery.hiddenClasses & (1 << modelData.cls)) !== 0
                        width: filterColumn.width
                        height: 44
                        opacity: library.gallery.smartAvailable ? 1 : .45
                        Text {
                            x: 8
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 80
                            text: Theme.tr(smartRow.modelData.en, smartRow.modelData.ru)
                            elide: Text.ElideRight
                            color: Theme.text
                            font.family: Theme.uiFont
                            font.pixelSize: 13
                            font.weight: Font.Bold
                        }
                        VSwitch {
                            anchors.right: parent.right
                            anchors.rightMargin: 6
                            anchors.verticalCenter: parent.verticalCenter
                            checked: smartRow.hidden
                            enabled: library.gallery.smartAvailable
                            onToggled: library.gallery.toggleClass(smartRow.modelData.cls)
                        }
                    }
                }

                Rectangle {
                    visible: library.gallery.filtersActive
                    x: 4
                    width: parent.width - 8
                    height: 44
                    radius: 22
                    color: resetArea.containsMouse ? Theme.fieldHover : Theme.field
                    Text {
                        anchors.centerIn: parent
                        text: Theme.tr("Reset filters", "Сбросить фильтры")
                        color: Theme.accent
                        font.family: Theme.uiFont
                        font.pixelSize: 13
                        font.weight: Font.Bold
                    }
                    MouseArea {
                        id: resetArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: library.gallery.clearFilters()
                    }
                }
                Item { width: 1; height: 2 }
            }
        }
    }

    // ---------------------------------------------------------- side menu --
    SideMenu {
        id: sideMenu
        frost: frost
        objectName: "sideMenu"
        anchors.fill: parent
        open: library.sideOpen
        gallery: library.gallery
        onFolderRequested: path => library.browseFolder(path)
        onRecentRequested: {
            search.dismiss()
            library.gallery.favouritesOnly = false
            library.setViewMode(0)
            library.gallery.sortField = GalleryModel.ByDate
            library.gallery.sortDescending = true
            library.sideOpen = false
        }
        onCloseRequested: library.sideOpen = false
    }
}
