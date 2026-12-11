import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

Page {
    id: page

    allowedOrientations: Orientation.All

    function soundfontSummary() {
        var list = klangfont.soundfonts
        if (list.length === 0)
            return qsTr("Keine SoundFont ausgewählt")
        var name = list[0].split("/").pop().replace(/\.sf[23]$/i, "")
        return list.length > 1 ? qsTr("%1 + %n weitere", "", list.length - 1).arg(name) : name
    }

    Component {
        id: midiPicker
        MultiFilePickerDialog {
            title: qsTr("MIDI-Dateien auswählen")
            nameFilters: ["*.mid", "*.midi", "*.kar", "*.rmi", "*.smf"]
            onAccepted: {
                var files = []
                for (var i = 0; i < selectedContent.count; ++i)
                    files.push(selectedContent.get(i).filePath)
                klangfont.addFiles(files, klangfont.state === 0)
            }
        }
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: klangfont.playlist

        PullDownMenu {
            MenuItem {
                text: qsTr("Wiedergabeliste leeren")
                visible: klangfont.playlist.length > 0
                onClicked: Remorse.popupAction(page, qsTr("Wiedergabeliste geleert"),
                                               function() { klangfont.clearPlaylist() })
            }
            MenuItem {
                text: qsTr("SoundFonts")
                onClicked: pageStack.push(Qt.resolvedUrl("SoundfontPage.qml"))
            }
            MenuItem {
                text: qsTr("MIDI-Dateien hinzufügen")
                onClicked: pageStack.push(midiPicker)
            }
        }

        header: Column {
            width: list.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: "Klangfont"
                description: page.soundfontSummary()
            }

            BackgroundItem {
                width: parent.width
                height: errorLabel.height + 2 * Theme.paddingMedium
                visible: klangfont.errorString.length > 0
                onClicked: klangfont.clearError()
                Label {
                    id: errorLabel
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    text: klangfont.errorString
                    wrapMode: Text.Wrap
                    color: Theme.errorColor
                    font.pixelSize: Theme.fontSizeSmall
                }
            }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium
                visible: klangfont.loading
                BusyIndicator {
                    size: BusyIndicatorSize.Small
                    running: klangfont.loading
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    text: qsTr("SoundFonts werden geladen …")
                    color: Theme.secondaryHighlightColor
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: klangfont.title || qsTr("Nichts ausgewählt")
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeLarge
                wrapMode: Text.Wrap
            }

            Slider {
                id: positionSlider
                width: parent.width
                minimumValue: 0
                maximumValue: Math.max(1, klangfont.duration)
                enabled: klangfont.currentIndex >= 0 && klangfont.duration > 0
                valueText: app.formatTime(value)
                label: klangfont.duration > 0 ? app.formatTime(klangfont.duration) : ""
                onDownChanged: if (!down) klangfont.seek(value)
                Binding {
                    target: positionSlider
                    property: "value"
                    value: klangfont.position
                    when: !positionSlider.down
                }
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.paddingLarge
                IconButton {
                    icon.source: "image://theme/icon-m-previous"
                    enabled: klangfont.currentIndex >= 0
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: klangfont.previous()
                }
                IconButton {
                    icon.source: klangfont.state === 1 ? "image://theme/icon-l-pause" : "image://theme/icon-l-play"
                    enabled: klangfont.playlist.length > 0 && klangfont.available
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: klangfont.playPause()
                }
                IconButton {
                    icon.source: "image://theme/icon-m-next"
                    enabled: klangfont.currentIndex >= 0
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: klangfont.next()
                }
                IconButton {
                    icon.source: "image://theme/icon-m-repeat"
                    highlighted: klangfont.repeat
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: klangfont.repeat = !klangfont.repeat
                }
            }

            Slider {
                id: gainSlider
                width: parent.width
                minimumValue: 0.05
                maximumValue: 1.0
                stepSize: 0.05
                label: qsTr("Verstärkung")
                valueText: Math.round(value * 100) + " %"
                value: klangfont.gain
                onValueChanged: if (down) klangfont.gain = value
                onDownChanged: if (!down) klangfont.gain = value
            }

            SectionHeader {
                text: qsTr("Wiedergabeliste")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: klangfont.playlist.length === 0
                text: qsTr("Ziehe nach unten, um MIDI-Dateien hinzuzufügen.")
                color: Theme.secondaryHighlightColor
                wrapMode: Text.Wrap
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeSmall
            readonly property bool current: index === klangfont.currentIndex

            Icon {
                id: stateIcon
                x: Theme.horizontalPageMargin
                width: visible ? Theme.iconSizeSmallPlus : 0
                height: width
                sourceSize { width: Theme.iconSizeSmallPlus; height: Theme.iconSizeSmallPlus }
                anchors.verticalCenter: parent.verticalCenter
                source: klangfont.state === 1 ? "image://theme/icon-m-play" : "image://theme/icon-m-pause"
                visible: item.current && klangfont.state !== 0
                color: Theme.highlightColor
            }
            Label {
                anchors {
                    left: stateIcon.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: modelData.split("/").pop()
                truncationMode: TruncationMode.Fade
                color: item.current || item.highlighted ? Theme.highlightColor : Theme.primaryColor
            }

            onClicked: klangfont.playIndex(index)
            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Entfernen")
                    onClicked: klangfont.removeFile(index)
                }
            }
        }

        VerticalScrollDecorator { }
    }
}
