import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtCore
import VetroLook.Shell

Window {
    id: window
    required property ViewerSession session
    required property GalleryModel gallery
    required property FolderModel folders
    property bool startLight: false
    property bool startSideOpen: false
    property bool usePreferences: true
    property bool canOpenFiles: false
    property bool canPlayVideo: false
    readonly property bool floating: visibility === Window.Windowed
    readonly property bool viewing: session.state !== ViewerSession.Closed
    readonly property real cornerRadius: floating && GraphicsInfo.api !== GraphicsInfo.Software ? 26 : 0
    function toggleFullScreen() { windowMotion.toggleFullScreen() }
    function toggleMaximized() { windowMotion.toggleMaximized() }
    readonly property bool videoPip: windowMotion.pictureInPicture
    function toggleVideoPip(size) { windowMotion.togglePictureInPicture(size) }
    function leaveVideoPip() { windowMotion.leavePictureInPicture() }
    function toggleVideoPin() { windowMotion.togglePictureInPicturePin() }
    function openVideoAddress() { videoAddress.open() }
    WindowMotion {
        id: windowMotion
        objectName: "windowMotion"
        window: windowMotionRoot
    }
    readonly property Window windowMotionRoot: window
    readonly property bool windowAnimating: windowMotion.running

    width: 1280
    height: 800
    minimumWidth: 800
    minimumHeight: 560
    visible: true
    title: viewing ? session.title + " — Vetro Look" : "Vetro Look"
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    Component.onCompleted: {
        if (startLight)
            Theme.light = true
        else if (usePreferences && prefs.theme.length > 0)
            Theme.light = prefs.theme === "light"
        if (usePreferences && prefs.language.length > 0)
            Theme.russian = prefs.language === "ru"
        if (realLibrary) {
            gallery.sortField = prefs.sortField
            gallery.sortDescending = prefs.sortDescending
            gallery.hiddenClasses = prefs.hiddenClasses
        }
        prefsReady = usePreferences
    }

    // Choices that should survive a restart; the demo gallery keeps none.
    property bool prefsReady: false
    readonly property bool realLibrary: gallery.rootFolder.length > 0
    Settings {
        id: prefs
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/vetrolook.ini"
        category: "Library"
        property string theme: ""
        property string language: ""
        property int sortField: 1
        property bool sortDescending: true
        property int hiddenClasses: 0
    }
    Connections {
        target: Theme
        enabled: window.prefsReady
        function onLightChanged() { prefs.theme = Theme.light ? "light" : "dark" }
        function onRussianChanged() { prefs.language = Theme.russian ? "ru" : "en" }
    }
    Connections {
        target: window.gallery
        enabled: window.prefsReady && window.realLibrary
        function onOrderChanged() {
            prefs.sortField = window.gallery.sortField
            prefs.sortDescending = window.gallery.sortDescending
        }
        function onFiltersChanged() { prefs.hiddenClasses = window.gallery.hiddenClasses }
    }
    onViewingChanged: {
        if (!viewing)
            Qt.callLater(libraryView.restoreFocus)
    }

    Shortcut {
        sequence: "Ctrl+T"
        onActivated: Theme.light = !Theme.light
    }
    Shortcut {
        sequences: [StandardKey.Open]
        enabled: window.canOpenFiles
        onActivated: files.open()
    }
    FileDialog {
        id: files
        title: Theme.tr("Open media file", "Открыть медиафайл")
        nameFilters: window.canPlayVideo
            ? [Theme.tr("Media files", "Медиафайлы") + " (*.jpg *.jpeg *.jfif *.png *.gif *.mp4 *.mov *.mkv *.webm *.avi *.wmv *.m4v *.ogv *.mpeg *.mpg *.ts *.m2ts *.flv *.mxf)"]
            : [Theme.tr("Images", "Изображения") + " (*.jpg *.jpeg *.jfif *.png *.gif)"]
        onAccepted: libraryControl.openFile(selectedFile)
    }
    Shortcut {
        sequence: "F11"
        onActivated: window.toggleFullScreen()
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: window.canPlayVideo && !window.videoPip
        onActivated: window.openVideoAddress()
    }
    Popup {
        id: videoAddress
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(450, window.width - 32)
        height: addressForm.implicitHeight + 32
        padding: 16
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onOpened: address.forceActiveFocus()
        function submit() {
            if (window.session.openVideoAddress(address.text))
                close()
            else
                badAddress.visible = true
        }
        background: GlassPanel { radius: 22 }
        contentItem: Column {
            id: addressForm
            spacing: 10
            Text {
                text: Theme.tr("Open video address", "Открыть адрес видео")
                color: Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            TextField {
                id: address
                width: parent.width
                height: 38
                leftPadding: 12
                selectByMouse: true
                placeholderText: "https://"
                placeholderTextColor: Theme.dim
                color: Theme.text
                font.family: Theme.uiFont
                Accessible.name: Theme.tr("HTTP or HTTPS address", "Адрес HTTP или HTTPS")
                onAccepted: videoAddress.submit()
                onTextEdited: badAddress.visible = false
                background: Rectangle { color: Theme.field; radius: height / 2 }
            }
            Text {
                id: badAddress
                visible: false
                text: Theme.tr("Enter a valid HTTP or HTTPS address.", "Введите действительный адрес HTTP или HTTPS.")
                color: Theme.text
                font.family: Theme.uiFont
            }
            LabelButton {
                anchors.right: parent.right
                text: Theme.tr("Open", "Открыть")
                selected: true
                width: 90
                height: 34
                onClicked: videoAddress.submit()
            }
        }
    }
    Shortcut {
        sequences: [StandardKey.Quit, "Ctrl+W"]
        onActivated: window.close()
    }

    Connections {
        target: window.session
        function onSelectionChanged() {
            if (window.session.currentId.length > 0)
                libraryView.remember(window.session.currentId)
        }
    }

    Item {
        id: surface
        anchors.fill: parent
        scale: windowMotion.contentScale
        layer.enabled: window.cornerRadius > 0
        layer.effect: ShaderEffect {
            property size itemSize: Qt.size(surface.width, surface.height)
            property real cornerRadius: window.cornerRadius
            property size cropScale: Qt.size(1, 1)
            fragmentShader: "qrc:/shaders/shaders/rounded.frag.qsb"
        }

        LibraryView {
            id: libraryView
            objectName: "library"
            anchors.fill: parent
            visible: !window.viewing || photoMorph.active
            enabled: !window.viewing
            window: window
            session: window.session
            gallery: window.gallery
            folders: window.folders
            startSideOpen: window.startSideOpen
            liftedPhotoId: photoMorph.showFrame ? photoMorph.assetId : ""
            onPhotoRequested: id => photoMorph.open(id)
        }

        PhotoViewer {
            id: photoViewer
            objectName: "viewer"
            anchors.fill: parent
            visible: window.viewing
            opacity: photoMorph.active ? photoMorph.progress : 1
            hidePhoto: photoMorph.showFrame
            window: window
            session: window.session
            gallery: window.gallery
            onCloseRequested: photoMorph.close()
        }

        PhotoMorph {
            id: photoMorph
            objectName: "photoMorph"
            anchors.fill: parent
            session: window.session
            library: libraryView
            viewer: photoViewer
        }

        Rectangle {
            anchors.fill: parent
            radius: window.cornerRadius
            color: "transparent"
            visible: window.floating
            border.color: Qt.rgba(1, 1, 1, .12)
        }
    }

    ResizeHandles {
        anchors.fill: parent
        visible: window.floating && !window.windowAnimating
        window: window
    }
}
