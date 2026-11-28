import QtQuick
import QtQuick.Dialogs
import VetroLook.Shell

// The glass sheet behind the top-left menu button.
Item {
    id: side
    property bool open: false
    required property GalleryModel gallery
    required property FrostBackdrop frost
    signal closeRequested()

    visible: reveal.value > 0.002
    Spring {
        id: reveal
        target: side.open ? 1 : 0
        stiffness: side.open ? 380 : 700        // sheetPresent / sheetDismissForced
        dampingRatio: side.open ? .86 : 1
        Component.onCompleted: snap(target)
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, .38 * Math.max(0, Math.min(1, reveal.value)))
        MouseArea {
            anchors.fill: parent
            enabled: side.open
            onClicked: side.closeRequested()
            onWheel: wheel => wheel.accepted = true
        }
    }

    component Caption: Text {
        color: Theme.dim
        font.family: Theme.uiFont
        font.pixelSize: 11
        font.weight: Font.Bold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: .6
    }

    GlassPanel {
        id: panel
        frost: side.frost
        width: 320
        height: parent.height - 24
        x: 12 - (width + 24) * (1 - reveal.value)
        y: 12
        radius: 26

        Column {
            x: 18
            y: 18
            width: parent.width - 36
            spacing: 14

            Row {
                spacing: 12
                DockButton {
                    glyph: "close"
                    text: Theme.tr("Close menu", "Закрыть меню")
                    onClicked: side.closeRequested()
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    Text {
                        text: "Vetro Look"
                        color: Theme.text
                        font.family: Theme.headingFont
                        font.pixelSize: 22
                        font.weight: Font.Bold
                    }
                    Text {
                        text: Qt.application.version
                        color: Theme.accent
                        font.family: Theme.uiFont
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }
                }
            }

            Rectangle { width: parent.width; height: 1; color: Theme.separator }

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

            Rectangle { width: parent.width; height: 1; color: Theme.separator }

            Caption { text: Theme.tr("Library", "Библиотека") }
            Text {
                width: parent.width
                text: side.gallery.rootFolder.length > 0 ? side.gallery.rootFolder
                      : Theme.tr("Demo gallery", "Демонстрационная галерея")
                wrapMode: Text.WrapAnywhere
                color: Theme.text
                font.family: Theme.uiFont
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
            Text {
                width: parent.width
                text: Theme.tr("%1 photos", "%1 фото").arg(side.gallery.total.toLocaleString(Qt.locale(), "f", 0))
                      + (side.gallery.scanning ? Theme.tr(", still scanning", ", поиск продолжается") : "")
                color: Theme.dim
                font.family: Theme.uiFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
            Rectangle {
                objectName: "chooseFolder"
                visible: typeof libraryControl !== "undefined"
                width: parent.width
                height: 44
                radius: 22
                color: chooseArea.containsMouse ? Theme.fieldHover : Theme.field
                Row {
                    anchors.centerIn: parent
                    spacing: 8
                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        name: "folder"
                        color: Theme.text
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: Theme.tr("Choose folder…", "Выбрать папку…")
                        color: Theme.text
                        font.family: Theme.uiFont
                        font.pixelSize: 13
                        font.weight: Font.Bold
                    }
                }
                MouseArea {
                    id: chooseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: folderDialog.open()
                }
            }

            LabelButton {
                width: parent.width
                glyph: "heart"
                text: side.gallery.favouritesOnly ? Theme.tr("Show all photos", "Показать все фото")
                                                    : Theme.tr("Favourites", "Избранное")
                selected: side.gallery.favouritesOnly
                onClicked: {
                    side.gallery.favouritesOnly = !side.gallery.favouritesOnly
                    side.closeRequested()
                }
            }
            Rectangle { width: parent.width; height: 1; color: Theme.separator }

            Row {
                spacing: 10
                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "sparkle"
                    color: side.gallery.smartAvailable ? Theme.accent : Theme.faint
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: Theme.tr("Smart Gallery", "Умная галерея")
                    color: Theme.text
                    font.family: Theme.uiFont
                    font.pixelSize: 14
                    font.weight: Font.Bold
                }
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: side.gallery.smartStatus.length > 0 ? side.gallery.smartStatus
                      : Theme.tr("Not used in the demo gallery.", "В демонстрационной галерее не используется.")
                color: Theme.dim
                font.family: Theme.uiFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }

        Text {
            x: 18
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 18
            width: parent.width - 36
            wrapMode: Text.WordWrap
            text: Theme.tr("Ctrl+F search  ·  Ctrl+T theme  ·  F11 full screen",
                           "Ctrl+F поиск  ·  Ctrl+T тема  ·  F11 во весь экран")
            color: Theme.faint
            font.family: Theme.uiFont
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
    }

    FolderDialog {
        id: folderDialog
        title: Theme.tr("Choose the library folder", "Выберите папку библиотеки")
        currentFolder: side.gallery.rootFolder.length > 0 ? "file:///" + side.gallery.rootFolder : ""
        onAccepted: libraryControl.openLibrary(selectedFolder)
    }
}
