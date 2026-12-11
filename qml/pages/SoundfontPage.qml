import QtQuick 2.0
import Sailfish.Silica 1.0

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
    function sizeOf(path) {
        var lib = klangfont.library
        for (var i = 0; i < lib.length; ++i)
            if (lib[i].path === path)
                return page.formatSize(lib[i].size)
        return ""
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

    SilicaListView {
        id: list
        anchors.fill: parent
        model: libraryModel

        PullDownMenu {
            MenuItem {
                text: qsTr("SoundFonts suchen")
                onClicked: {
                    var start = klangfont.soundfonts.length > 0
                            ? klangfont.soundfonts[0].substring(0, klangfont.soundfonts[0].lastIndexOf("/"))
                            : (libraryModel.count > 0 ? libraryModel.get(0).folder : klangfont.lastFolder)
                    pageStack.push(Qt.resolvedUrl("BrowserPage.qml"), { soundfonts: true, path: start })
                }
            }
        }

        header: Column {
            width: list.width

            PageHeader {
                title: qsTr("SoundFonts")
                description: klangfont.loading ? qsTr("Wird geladen …")
                                               : qsTr("%n aktiv", "", klangfont.soundfonts.length)
            }

            SectionHeader {
                text: qsTr("Stapel")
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
                Item {
                    width: parent.width
                    height: card.height + Theme.paddingSmall

                    Rectangle {
                        id: card
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        height: Theme.itemSizeMedium
                        radius: Theme.paddingMedium
                        color: Theme.rgba(Theme.highlightBackgroundColor, index === 0 ? 0.18 : 0.08)

                        Rectangle {
                            id: rank
                            x: Theme.paddingMedium
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.iconSizeSmallPlus
                            height: width
                            radius: width / 2
                            color: "transparent"
                            border.width: 1
                            border.color: Theme.highlightColor
                            Label {
                                anchors.centerIn: parent
                                text: index + 1
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.highlightColor
                            }
                        }
                        Column {
                            anchors {
                                left: rank.right
                                leftMargin: Theme.paddingMedium
                                right: buttons.left
                                verticalCenter: parent.verticalCenter
                            }
                            Label {
                                width: parent.width
                                text: page.baseName(modelData)
                                color: Theme.highlightColor
                                truncationMode: TruncationMode.Fade
                            }
                            Label {
                                width: parent.width
                                text: page.sizeOf(modelData)
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.secondaryHighlightColor
                            }
                        }
                        Row {
                            id: buttons
                            anchors {
                                right: parent.right
                                verticalCenter: parent.verticalCenter
                            }
                            IconButton {
                                icon.source: "image://theme/icon-m-up"
                                visible: klangfont.soundfonts.length > 1
                                enabled: index > 0
                                onClicked: klangfont.moveSoundfont(index, -1)
                            }
                            IconButton {
                                icon.source: "image://theme/icon-m-clear"
                                onClicked: klangfont.removeSoundfont(index)
                            }
                        }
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
                text: qsTr("Ziehe nach unten, um SoundFonts zu suchen.")
            }
        }

        section.property: "folder"
        section.delegate: Item {
            width: list.width
            height: Theme.itemSizeExtraSmall
            Icon {
                id: folderIcon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeSmall
                height: width
                sourceSize { width: Theme.iconSizeSmall; height: Theme.iconSizeSmall }
                source: "image://theme/icon-m-file-folder"
                opacity: 0.6
            }
            Label {
                anchors {
                    left: folderIcon.right
                    leftMargin: Theme.paddingSmall
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: section.indexOf("/run/media/") === 0
                      ? qsTr("Speicherkarte") + " · " + section.split("/").pop()
                      : section
                truncationMode: TruncationMode.Fade
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            readonly property bool active: model.rank >= 0

            Icon {
                id: stateIcon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: item.active ? "image://theme/icon-m-acknowledge" : "image://theme/icon-m-file-audio"
                highlighted: item.active || item.highlighted
                opacity: item.active ? 1 : 0.5
            }
            Column {
                anchors {
                    left: stateIcon.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: model.name
                    truncationMode: TruncationMode.Fade
                    color: item.active || item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    text: item.active ? qsTr("%1 · Position %2 im Stapel").arg(page.formatSize(model.size)).arg(model.rank + 1)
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
                    text: qsTr("Oben in den Stapel legen")
                    visible: !item.active
                    onClicked: klangfont.addSoundfont(model.path)
                }
                MenuItem {
                    text: qsTr("Aus dem Stapel nehmen")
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
