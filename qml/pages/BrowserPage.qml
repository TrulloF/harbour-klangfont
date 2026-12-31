import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

// Single-page file browser: folders open in place, so one back swipe
// always returns to where the browser was opened.
Page {
    id: page

    property bool soundfonts: false   // false: MIDI files, true: SoundFonts
    property string path: klangfont.lastFolder
    readonly property string parentPath: klangfont.parentFolder(path)
    property int fileCount: 0
    // MIDI files marked by tapping, in that order; kept when the folder changes
    property var selection: []

    allowedOrientations: Orientation.All

    function folderName(p) {
        var places = klangfont.places()
        for (var i = 0; i < places.length; ++i)
            if (places[i].path === p)
                return places[i].name
        return p.split("/").pop() || p
    }
    function formatSize(bytes) {
        return bytes >= 1048576 ? (bytes / 1048576).toFixed(bytes >= 104857600 ? 0 : 1) + " MB"
             : Math.max(1, Math.round(bytes / 1024)) + " kB"
    }
    function reload() {
        entries.clear()
        var list = klangfont.listDirectory(path, soundfonts)
        var files = 0
        for (var i = 0; i < list.length; ++i) {
            entries.append(list[i])
            if (!list[i].dir)
                ++files
        }
        fileCount = files
        view.positionViewAtBeginning()
    }
    function toggle(file) {
        selection = selection.indexOf(file) >= 0
                ? selection.filter(function(p) { return p !== file })
                : selection.concat([file])
    }
    function selectAll() {
        var files = []
        for (var i = 0; i < entries.count; ++i)
            if (!entries.get(i).dir)
                files.push(entries.get(i).path)
        selection = files
    }
    Connections {
        target: fileActions
        onDone: {
            if (op !== "copy")
                page.selection = page.selection.filter(function(p) { return p !== path })
            var y = view.contentY - view.originY
            page.reload()
            view.contentY = view.originY + y
            view.returnToBounds()
        }
    }
    function notify(text) {
        Notices.show(text, Notice.Short, Notice.Bottom)
    }

    onPathChanged: {
        fileActions.countdowns.abort(page)
        reload()
        if (!soundfonts)
            klangfont.lastFolder = path
    }
    Component.onCompleted: reload()

    ListModel { id: entries }

    SilicaListView {
        id: view
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            bottom: selectionBar.top
        }
        clip: selectionBar.visible
        model: entries

        PullDownMenu {
            MenuItem {
                visible: page.soundfonts
                text: qsTr("Diesen Ordner zur Bibliothek hinzufügen")
                enabled: page.fileCount > 0
                onClicked: {
                    klangfont.addFolder(page.path)
                    pageStack.pop()
                }
            }
            MenuItem {
                visible: !page.soundfonts
                text: qsTr("Ordner zur Wiedergabeliste hinzufügen")
                onClicked: {
                    var files = klangfont.midiFiles(page.path, true)
                    klangfont.addFiles(files, klangfont.state === 0)
                    page.notify(qsTr("%n Titel hinzugefügt", "", files.length))
                }
            }
            MenuItem {
                visible: !page.soundfonts
                text: qsTr("Diesen Ordner abspielen")
                enabled: page.fileCount > 0
                onClicked: {
                    klangfont.playFolder(page.path, "")
                    pageStack.pop()
                }
            }
            MenuItem {
                visible: !page.soundfonts
                text: page.selection.length > 0 ? qsTr("Auswahl aufheben") : qsTr("Alle auswählen")
                enabled: page.selection.length > 0 || page.fileCount > 0
                onClicked: {
                    if (page.selection.length > 0)
                        page.selection = []
                    else
                        page.selectAll()
                }
            }
        }

        header: Column {
            width: view.width

            PageHeader {
                title: page.folderName(page.path)
                description: page.soundfonts ? qsTr("SoundFonts suchen") : qsTr("MIDI-Dateien")
            }

            ComboBox {
                id: placeBox
                readonly property var places: klangfont.places()
                readonly property int place: {
                    // the deepest place that holds the folder
                    var best = -1
                    for (var i = 0; i < places.length; i++) {
                        var p = places[i].path
                        if ((page.path + "/").indexOf(p === "/" ? p : p + "/") === 0
                                && (best < 0 || p.length > places[best].path.length))
                            best = i
                    }
                    return best
                }
                label: qsTr("Ort")
                value: place >= 0 ? places[place].name : ""
                automaticSelection: false
                currentIndex: -1
                menu: ContextMenu {
                    Repeater {
                        model: placeBox.places
                        MenuItem {
                            text: modelData.name
                            onClicked: page.path = modelData.path
                        }
                    }
                }
            }

            BackgroundItem {
                id: upItem
                width: parent.width
                visible: page.parentPath.length > 0
                onClicked: page.path = page.parentPath
                Icon {
                    id: upIcon
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://theme/icon-m-up"
                    highlighted: upItem.highlighted
                }
                Label {
                    anchors {
                        left: upIcon.right
                        leftMargin: Theme.paddingMedium
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    text: page.folderName(page.parentPath)
                    color: upItem.highlighted ? Theme.highlightColor : Theme.secondaryColor
                    truncationMode: TruncationMode.Fade
                }
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: model.dir ? Theme.itemSizeSmall : Theme.itemSizeMedium
            readonly property bool marked: page.selection.indexOf(model.path) >= 0
            highlighted: down || menuOpen || marked

            Icon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: model.dir ? "image://theme/icon-m-file-folder"
                      : page.soundfonts ? "image://theme/icon-m-sounds" : "image://theme/icon-m-file-audio"
                highlighted: item.highlighted
            }
            Column {
                anchors {
                    left: icon.right
                    leftMargin: Theme.paddingMedium
                    right: item.marked ? mark.left : parent.right
                    rightMargin: item.marked ? Theme.paddingMedium : Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: model.dir ? model.name : model.name.replace(/\.[^.]+$/, "")
                    color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    visible: !model.dir
                    text: page.formatSize(model.size)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }

            Icon {
                id: mark
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                visible: item.marked
                source: "image://theme/icon-m-acknowledge"
                highlighted: true
            }

            onClicked: {
                if (model.dir) {
                    page.path = model.path
                } else if (page.soundfonts) {
                    klangfont.addFolder(page.path)
                    klangfont.useOnlySoundfont(model.path)
                    pageStack.pop()
                } else {
                    page.toggle(model.path)
                }
            }

            CountdownRow {
                countdowns: fileActions.countdowns
                owner: page
                path: model.path
                target: item.contentItem
            }

            menu: ContextMenu {
                // folders
                MenuItem {
                    visible: model.dir && !page.soundfonts
                    text: qsTr("Abspielen")
                    onClicked: {
                        klangfont.playFolder(model.path, "")
                        pageStack.pop()
                    }
                }
                MenuItem {
                    visible: model.dir && !page.soundfonts
                    text: qsTr("Zur Wiedergabeliste hinzufügen")
                    onClicked: {
                        var files = klangfont.midiFiles(model.path, true)
                        klangfont.addFiles(files, klangfont.state === 0)
                        page.notify(qsTr("%n Titel hinzugefügt", "", files.length))
                    }
                }
                MenuItem {
                    visible: model.dir && page.soundfonts
                    text: qsTr("Zur Bibliothek hinzufügen")
                    onClicked: {
                        klangfont.addFolder(model.path)
                        page.notify(qsTr("Ordner hinzugefügt"))
                    }
                }
                // MIDI files
                MenuItem {
                    visible: !model.dir && !page.soundfonts
                    text: qsTr("Abspielen")
                    onClicked: {
                        klangfont.playFile(model.path)
                        pageStack.pop()
                    }
                }
                MenuItem {
                    visible: !model.dir && !page.soundfonts
                    text: qsTr("Zur Wiedergabeliste hinzufügen")
                    onClicked: {
                        klangfont.addFiles([model.path], klangfont.state === 0)
                        page.notify(qsTr("%n Titel hinzugefügt", "", 1))
                    }
                }
                MenuItem {
                    visible: !model.dir && !page.soundfonts
                    text: qsTr("Ordner ab hier abspielen")
                    onClicked: {
                        klangfont.playFolder(page.path, model.path)
                        pageStack.pop()
                    }
                }
                // SoundFonts
                MenuItem {
                    visible: !model.dir && page.soundfonts
                    text: qsTr("Oben in den Stapel legen")
                    onClicked: {
                        klangfont.addSoundfont(model.path)
                        page.notify(qsTr("In den Stapel gelegt"))
                    }
                }
                // Files only: a folder may hold more than this list shows
                MenuItem {
                    visible: !model.dir
                    text: qsTr("Kopieren")
                    onClicked: fileActions.transfer(model.path, false)
                }
                MenuItem {
                    visible: !model.dir
                    text: qsTr("Verschieben")
                    onClicked: fileActions.transfer(model.path, true)
                }
                MenuItem {
                    visible: !model.dir
                    text: qsTr("Löschen")
                    onClicked: fileActions.remove(page, model.path)
                }
            }
        }

        ViewPlaceholder {
            enabled: entries.count === 0
            text: page.soundfonts ? qsTr("Keine SoundFonts in diesem Ordner")
                                  : qsTr("Keine MIDI-Dateien in diesem Ordner")
            hintText: qsTr("Wähle oben einen anderen Ort.")
        }

        VerticalScrollDecorator { }
    }

    // what to do with the marked files
    Item {
        id: selectionBar
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: visible ? selectionButtons.height + 2 * Theme.paddingLarge : 0
        visible: page.selection.length > 0

        Row {
            id: selectionButtons
            x: Theme.horizontalPageMargin
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 2 * x
            spacing: Theme.paddingMedium

            Button {
                width: (parent.width - parent.spacing) / 2
                text: qsTr("Abspielen (%1)").arg(page.selection.length)
                onClicked: {
                    // a single file joins the playlist, several replace it like a folder
                    if (page.selection.length === 1)
                        klangfont.playFile(page.selection[0])
                    else
                        klangfont.playFiles(page.selection)
                    pageStack.pop()
                }
            }
            Button {
                width: (parent.width - parent.spacing) / 2
                text: qsTr("Hinzufügen (%1)").arg(page.selection.length)
                onClicked: {
                    var files = page.selection
                    klangfont.addFiles(files, klangfont.state === 0)
                    page.selection = []
                    page.notify(qsTr("%n Titel hinzugefügt", "", files.length))
                }
            }
        }
    }
}
