import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Qt.labs.folderlistmodel
import VetroLook.Shell

Item {
    id: side
    property bool open: false
    required property GalleryModel gallery
    required property FrostBackdrop frost
    readonly property string path: gallery.rootFolder.length > 0 ? (gallery.folder || gallery.rootFolder) : ""
    readonly property var places: libraryControl.locations()
    property bool settingsOpen: false
    signal closeRequested()
    signal folderRequested(string path)
    signal recentRequested()

    visible: reveal.value > .002
    Spring {
        id: reveal
        target: side.open ? 1 : 0
        stiffness: side.open ? 380 : 700
        dampingRatio: side.open ? .86 : 1
        Component.onCompleted: snap(target)
    }
    FolderListModel {
        id: childrenModel
        folder: libraryControl.folderUrl(side.path)
        showFiles: false
        showDotAndDotDot: false
        showOnlyReadable: true
        caseSensitive: false
    }
    onPathChanged: if (files) files.positionViewAtBeginning()

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, .22 * Math.max(0, Math.min(1, reveal.value)))
        MouseArea {
            anchors.fill: parent
            enabled: side.open
            onClicked: side.closeRequested()
            onWheel: wheel => wheel.accepted = true
        }
    }

    component Caption: Text {
        leftPadding: 12
        topPadding: 12
        bottomPadding: 3
        color: Theme.dim
        font.family: Theme.uiFont
        font.pixelSize: 11
        font.weight: Font.Bold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: .6
    }
    component FolderRow: Button {
        id: row
        property string glyph: "folder"
        property bool current: false
        property int indent: 0
        width: ListView.view ? ListView.view.width : (parent?.width ?? 0)
        height: 42
        text: ""
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: text
        background: Rectangle {
            radius: 14
            color: row.current ? Theme.fieldHover : row.down ? Theme.press : row.hovered ? Theme.field : "transparent"
            border.width: row.visualFocus ? 1 : 0
            border.color: Theme.accent
        }
        contentItem: Item {
            Icon {
                x: row.indent + 8
                anchors.verticalCenter: parent.verticalCenter
                width: 19
                height: 19
                name: row.glyph
                color: row.current ? Theme.accent : Theme.text
            }
            Text {
                x: row.indent + 38
                width: parent.width - x - 8
                anchors.verticalCenter: parent.verticalCenter
                text: row.text
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: row.current ? Theme.accent : Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
        }
    }

    GlassPanel {
        id: panel
        frost: side.frost
        width: 350
        height: parent.height - 24
        x: 12 - (width + 24) * (1 - reveal.value)
        y: 12
        radius: 26

        IconButton {
            x: 12
            y: 12
            glyph: "close"
            text: Theme.tr("Close menu", "Закрыть меню")
            onClicked: side.closeRequested()
        }
        Column {
            x: 64
            y: 16
            spacing: 4
            Text {
                text: Theme.tr("FILES", "ФАЙЛЫ")
                font.family: Theme.headingFont
                font.pixelSize: 28
                font.weight: Font.Bold
                color: Theme.text
            }
            Text {
                text: "VETRO LOOK  ·  " + Qt.application.version
                font.family: Theme.uiFont
                font.pixelSize: 10
                color: Theme.dim
            }
        }

        ListView {
            id: files
            objectName: "sidebarFolders"
            x: 12
            y: 84
            width: parent.width - 24
            height: footer.y - y - 8
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            spacing: 3
            model: side.path.length > 0 ? childrenModel : null
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            header: Column {
                width: files.width
                spacing: 3
                FolderRow {
                    glyph: "recent"
                    text: Theme.tr("Recent", "Недавние")
                    current: side.gallery.folder.length === 0 && !side.gallery.favouritesOnly
                    onClicked: side.recentRequested()
                }
                FolderRow {
                    glyph: "heart"
                    text: Theme.tr("Favourites", "Избранное")
                    current: side.gallery.favouritesOnly
                    onClicked: { side.gallery.favouritesOnly = !side.gallery.favouritesOnly; side.closeRequested() }
                }
                Caption {
                    visible: side.path.length > 0
                    text: Theme.tr("Current path", "Текущий путь")
                }
                Repeater {
                    model: libraryControl.breadcrumbs(side.path)
                    FolderRow {
                        required property int index
                        required property var modelData
                        indent: Math.min(6, index) * 12
                        text: modelData.name
                        current: modelData.path === side.path && !side.gallery.favouritesOnly
                        onClicked: side.folderRequested(modelData.path)
                    }
                }
                Caption {
                    visible: side.path.length > 0
                    text: Theme.tr("Folders", "Папки")
                }
                Text {
                    visible: side.path.length > 0 && childrenModel.count === 0
                    leftPadding: 12
                    text: childrenModel.status === FolderListModel.Loading
                        ? Theme.tr("Reading…", "Чтение…") : Theme.tr("No subfolders", "Нет вложенных папок")
                    color: Theme.faint
                    font.family: Theme.uiFont
                    font.pixelSize: 12
                }
            }

            delegate: FolderRow {
                objectName: "sidebarFolderRow"
                required property string fileName
                required property string filePath
                text: fileName
                onClicked: side.folderRequested(filePath)
            }

            footer: Column {
                width: files.width
                spacing: 3
                Caption { text: Theme.tr("Locations", "Расположения") }
                Repeater {
                    model: side.places
                    FolderRow {
                        required property var modelData
                        glyph: modelData.glyph
                        text: modelData.russian ? Theme.tr(modelData.name, modelData.russian) : modelData.name
                        current: modelData.path === side.path && !side.gallery.favouritesOnly
                        onClicked: side.folderRequested(modelData.path)
                    }
                }
                FolderRow {
                    objectName: "chooseFolder"
                    text: Theme.tr("Choose folder…", "Выбрать папку…")
                    onClicked: folderDialog.open()
                }
            }
        }

        Column {
            id: footer
            x: 12
            width: parent.width - 24
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 12
            spacing: 5
            Rectangle { width: parent.width; height: 1; color: Theme.separator }
            Item {
                width: parent.width
                height: side.settingsOpen ? settings.implicitHeight + 4 : 0
                clip: true
                enabled: side.settingsOpen
                Behavior on height { NumberAnimation { duration: 190; easing.type: Easing.OutCubic } }
                Column {
                    id: settings
                    width: parent.width
                    spacing: 6
                    Caption { text: Theme.tr("Theme", "Тема") }
                    SegmentedSlider {
                        segmentWidth: (parent.width - 8) / 2
                        options: [{ text: Theme.tr("Dark", "Тёмная"), glyph: "moon" },
                                  { text: Theme.tr("Light", "Светлая"), glyph: "sun" }]
                        currentIndex: Theme.light ? 1 : 0
                        onActivated: index => Theme.light = index === 1
                    }
                    Caption { text: Theme.tr("Language", "Язык") }
                    SegmentedSlider {
                        segmentWidth: (parent.width - 8) / 2
                        options: [{ text: "English" }, { text: "Русский" }]
                        currentIndex: Theme.russian ? 1 : 0
                        onActivated: index => Theme.russian = index === 1
                    }
                    FolderRow {
                        objectName: "startQuickLook"
                        visible: libraryControl.quickLookAvailable()
                        glyph: "image"
                        text: Theme.tr("Start Explorer Quick Look", "Запустить быстрый просмотр в Проводнике")
                        onClicked: libraryControl.startQuickLook()
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: side.gallery.smartStatus || Theme.tr("Smart Gallery is off", "Умная галерея выключена")
                        font.family: Theme.uiFont
                        font.pixelSize: 11
                        color: Theme.dim
                    }
                }
            }
            FolderRow {
                glyph: "settings"
                text: Theme.tr("Settings", "Настройки")
                current: side.settingsOpen
                onClicked: side.settingsOpen = !side.settingsOpen
            }
        }
    }

    FolderDialog {
        id: folderDialog
        title: Theme.tr("Choose the library folder", "Выберите папку библиотеки")
        currentFolder: libraryControl.folderUrl(side.path)
        onAccepted: libraryControl.openLibrary(selectedFolder)
    }
}
