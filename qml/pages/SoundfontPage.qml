import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

Page {
    id: page

    allowedOrientations: Orientation.All

    function baseName(path) {
        return path.split("/").pop().replace(/\.sf[23]$/i, "")
    }
    function formatSize(bytes) {
        return bytes >= 1073741824 ? (bytes / 1073741824).toFixed(1) + " GB"
             : Math.max(1, Math.round(bytes / 1048576)) + " MB"
    }

    ListModel { id: libraryModel }

    function fillLibrary() {
        libraryModel.clear()
        var lib = klangfont.library
        for (var i = 0; i < lib.length; ++i)
            libraryModel.append(lib[i])
    }

    Connections {
        target: klangfont
        onLibraryChanged: page.fillLibrary()
    }
    Component.onCompleted: {
        klangfont.refreshLibrary()
        fillLibrary()
    }

    Component {
        id: filePicker
        FilePickerPage {
            title: qsTr("SoundFont auswählen")
            nameFilters: ["*.sf2", "*.sf3"]
            onSelectedContentPropertiesChanged: klangfont.addSoundfont(selectedContentProperties.filePath)
        }
    }
    Component {
        id: folderPicker
        FolderPickerDialog {
            title: qsTr("Ordner mit SoundFonts")
            onAccepted: klangfont.addFolder(selectedPath)
        }
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: libraryModel

        PullDownMenu {
            MenuItem {
                text: qsTr("Ordner hinzufügen")
                onClicked: pageStack.push(folderPicker)
            }
            MenuItem {
                text: qsTr("SoundFont-Datei hinzufügen")
                onClicked: pageStack.push(filePicker)
            }
        }

        header: Column {
            width: list.width

            PageHeader {
                title: qsTr("SoundFonts")
            }

            SectionHeader {
                text: qsTr("Aktiv")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                text: klangfont.soundfonts.length === 0
                      ? qsTr("Noch keine SoundFont aktiv. Tippe unten auf eine SoundFont, um sie zu verwenden.")
                      : qsTr("Die oberste SoundFont hat Vorrang. Instrumente, die ihr fehlen, kommen aus den darunter liegenden.")
            }

            Item { width: 1; height: Theme.paddingMedium }

            Repeater {
                model: klangfont.soundfonts
                ListItem {
                    id: activeItem
                    width: parent.width
                    contentHeight: Theme.itemSizeSmall
                    Label {
                        id: rankLabel
                        x: Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        text: (index + 1) + "."
                        color: Theme.highlightColor
                    }
                    Label {
                        anchors {
                            left: rankLabel.right
                            leftMargin: Theme.paddingMedium
                            right: upButton.left
                            verticalCenter: parent.verticalCenter
                        }
                        text: page.baseName(modelData)
                        truncationMode: TruncationMode.Fade
                        color: Theme.highlightColor
                    }
                    IconButton {
                        id: upButton
                        anchors { right: removeButton.left; verticalCenter: parent.verticalCenter }
                        icon.source: "image://theme/icon-m-up"
                        visible: klangfont.soundfonts.length > 1
                        enabled: index > 0
                        onClicked: klangfont.moveSoundfont(index, -1)
                    }
                    IconButton {
                        id: removeButton
                        anchors { right: parent.right; rightMargin: Theme.paddingSmall; verticalCenter: parent.verticalCenter }
                        icon.source: "image://theme/icon-m-clear"
                        onClicked: klangfont.removeSoundfont(index)
                    }
                }
            }

            SectionHeader {
                text: qsTr("Verfügbar")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                visible: libraryModel.count === 0
                text: qsTr("Ziehe nach unten, um einen Ordner mit SoundFonts hinzuzufügen.")
            }
        }

        section.property: "folder"
        section.delegate: Item {
            width: list.width
            height: Theme.itemSizeExtraSmall
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Theme.paddingSmall
                text: section
                truncationMode: TruncationMode.Elide
                elide: Text.ElideMiddle
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            readonly property bool active: model.rank >= 0

            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: model.name
                    truncationMode: TruncationMode.Fade
                    color: item.active || item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    text: item.active ? qsTr("%1 · aktiv (%2.)").arg(page.formatSize(model.size)).arg(model.rank + 1)
                                      : page.formatSize(model.size)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.active || item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }

            onClicked: klangfont.useOnlySoundfont(model.path)
            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Nur diese verwenden")
                    onClicked: klangfont.useOnlySoundfont(model.path)
                }
                MenuItem {
                    text: qsTr("Oben hinzufügen")
                    visible: !item.active
                    onClicked: klangfont.addSoundfont(model.path)
                }
                MenuItem {
                    text: qsTr("Nicht mehr verwenden")
                    visible: item.active
                    onClicked: klangfont.removeSoundfont(model.rank)
                }
                MenuItem {
                    text: qsTr("Ordner aus der Liste entfernen")
                    visible: model.removable
                    onClicked: klangfont.removeFolder(model.folder)
                }
            }
        }

        VerticalScrollDecorator { }
    }
}
