import QtQuick
import VetroLook.Shell

// VAP FolderMorph: one progress interpolates the rectangles, and a separate
// spring tilts the plate. Positions belong to the grids' current layout.
Item {
    id: morph
    objectName: "folderMorph"
    required property GridView photoGrid
    required property GridView folderGrid
    required property GalleryModel gallery
    required property FolderModel folders
    property string phase: "closed"
    property string path: ""
    property real homeScroll: 0
    property var origins: []
    property var flights: []
    property bool gesturing: false
    property point pivot: Qt.point(width / 2, height / 2)
    property real scrubProgress: 1
    property real scrubVelocity: 0
    property double scrubTime: 0
    readonly property bool active: phase !== "closed" && phase !== "open"
    readonly property bool flying: phase === "opening" || phase === "returning"
                                   || phase === "scrubbing" || phase === "recovering"
    readonly property real progress: phase === "scrubbing" ? scrubProgress : flight.value
    readonly property real plateProgress: plate.value
    readonly property real homeOpacity: 1 - clamp(progress * 1.6)
    readonly property real folderOpacity: clamp(progress * 1.4 - .2)
    readonly property real folderScale: gesturing ? .5 + .5 * clamp(progress, 1.06) : 1

    signal folderEntered()
    signal folderLeft()

    function clamp(value, maximum = 1) {
        return Math.min(maximum, Math.max(0, value))
    }
    function lerp(a, b, p) {
        return a + (b - a) * p
    }
    function cardOrigins(card) {
        return card.sheets.map((sheet, slot) => ({
            slot: slot, id: sheet.id, thumbnail: sheet.thumbnail,
            from: card.paperBounds(slot, morph), angle: card.poses[slot][2]
        }))
    }
    function photoBounds(id) {
        const tile = photoGrid.itemAtIndex(gallery.rowOf(id))
        if (!tile)
            return null
        const point = tile.mapToItem(morph, 0, 0)
        return point.y + tile.tileHeight > 0 && point.y < height
               ? Qt.rect(point.x, point.y, tile.tileWidth, tile.tileHeight) : null
    }
    function measure(papers, returning) {
        const measured = []
        for (const paper of papers) {
            let target = photoBounds(paper.id)
            if (!target && returning) {
                const previous = flights.find(sheet => sheet.id === paper.id)?.to
                const rect = previous ?? paper.from
                target = Qt.rect(rect.x, -rect.height, rect.width, rect.height)
            }
            if (target)
                measured.push(Object.assign({to: target}, paper))
        }
        return measured
    }
    function hidesTarget(id) {
        return flying && progress < .999 && flights.some(paper => paper.id === id)
    }
    function enter(card) {
        if (phase !== "closed")
            return
        path = card.folderPath
        homeScroll = folderGrid.contentY
        origins = cardOrigins(card)
        phase = "measuringOpen"
        gallery.folder = path
        photoGrid.forceLayout()
        photoGrid.currentIndex = photoGrid.count > 0 ? 0 : -1
        photoGrid.positionViewAtBeginning()
        layoutWait.frames = 0
        layoutWait.start()
    }
    function restoreHome() {
        const row = folders.rowOf(path)
        folderGrid.forceLayout()
        folderGrid.contentY = homeScroll
        if (row >= 0) {
            folderGrid.currentIndex = row
            folderGrid.positionViewAtIndex(row, GridView.Visible)
        }
        return folderGrid.itemAtIndex(row)
    }
    function leave() {
        if (phase !== "open")
            return
        phase = "measuringClose"
        layoutWait.frames = 0
        layoutWait.start()
    }
    function reset() {
        layoutWait.stop()
        phase = "closed"
        flight.snap(0)
        plate.snap(0)
        path = ""
        flights = []
        origins = []
        gesturing = false
    }
    function finish() {
        if (phase === "opening" && !flight.moving && !plate.moving) {
            phase = "open"
            folderEntered()
        } else if (phase === "returning" && !flight.moving) {
            phase = "settling"
        } else if (phase === "settling" && !plate.moving) {
            gallery.folder = ""
            restoreHome()
            reset()
            folderLeft()
        } else if (phase === "recovering" && !flight.moving) {
            gesturing = false
            phase = "open"
            folderEntered()
        }
    }

    function beginScrub() {
        if (phase !== "open")
            return
        phase = "scrubbing"
        const card = restoreHome()
        const papers = card ? cardOrigins(card) : origins
        flights = measure(papers, true)
        if (papers.length > 0) {
            const center = papers.reduce((sum, paper) => Qt.point(
                sum.x + paper.from.x + paper.from.width / 2,
                sum.y + paper.from.y + paper.from.height / 2), Qt.point(0, 0))
            pivot = Qt.point(center.x / papers.length, center.y / papers.length)
        } else {
            pivot = Qt.point(width / 2, height / 2)
        }
        scrubProgress = 1
        scrubVelocity = 0
        scrubTime = 0
        gesturing = true
    }
    function scrub(ratio, time) {
        if (phase !== "scrubbing")
            return
        const p = clamp(ratio >= 1 ? 1 + (ratio - 1) * .18 : 1 - (1 - ratio) * 1.48, 1.06)
        if (scrubTime !== 0) {
            const dt = Math.max((time - scrubTime) / 1000, .008)
            scrubVelocity = .5 * scrubVelocity + .5 * (p - scrubProgress) / dt
        }
        scrubProgress = p
        scrubTime = time
    }
    function endScrub(cancelled) {
        if (phase !== "scrubbing")
            return
        phase = !cancelled && (scrubProgress < .7 || scrubVelocity < -1.1) ? "returning" : "recovering"
        flight.snap(scrubProgress)
        flight.velocity = scrubVelocity
        Qt.callLater(finish)
    }

    Timer {
        id: layoutWait
        property int frames: 0
        interval: 16
        repeat: true
        onTriggered: {
            if (++frames < 2)
                return
            if (morph.phase === "measuringOpen") {
                morph.photoGrid.forceLayout()
                const targets = morph.measure(morph.origins, false)
                if (targets.length < morph.origins.length && frames < 8)
                    return
                morph.flights = targets
                morph.phase = "opening"
            } else if (morph.phase === "measuringClose") {
                const card = morph.restoreHome()
                morph.flights = morph.measure(card ? morph.cardOrigins(card) : morph.origins, true)
                morph.phase = "returning"
            }
            stop()
        }
    }
    Spring {
        id: flight
        target: ["opening", "open", "measuringClose", "scrubbing", "recovering"].includes(morph.phase) ? 1 : 0
        stiffness: morph.phase === "returning" ? 438.6 : 186.6
        dampingRatio: morph.phase === "returning" ? 1 : .92
        Component.onCompleted: snap(0)
        onMovingChanged: if (!moving) Qt.callLater(morph.finish)
    }
    Spring {
        id: plate
        target: ["closed", "measuringOpen", "settling"].includes(morph.phase) ? 0 : 1
        stiffness: Math.pow(2 * Math.PI / (morph.phase === "settling" ? .16 : .24), 2)
        dampingRatio: morph.phase === "settling" ? 1 : .88
        Component.onCompleted: snap(0)
        onMovingChanged: if (!moving) Qt.callLater(morph.finish)
    }

    Repeater {
        model: morph.flying ? morph.flights : []
        FolderPaper {
            required property var modelData
            readonly property real p: morph.progress
            slot: modelData.slot
            thumbnail: modelData.thumbnail
            decodeEdge: 384
            x: morph.lerp(modelData.from.x, modelData.to.x, p)
            y: morph.lerp(modelData.from.y, modelData.to.y, p)
            width: morph.lerp(modelData.from.width, modelData.to.width, p)
            height: morph.lerp(modelData.from.height, modelData.to.height, p)
            rotation: modelData.angle * (1 - p)
            radius: morph.lerp(9, 16, p)
            rimAlpha: .9 * (1 - morph.clamp(p))
            shadowAlpha: 1 - morph.clamp(p)
            z: slot === 0 ? 2 : slot - 1
        }
    }
}
