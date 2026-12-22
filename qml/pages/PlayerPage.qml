import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool hasTrack: klangfont.currentIndex >= 0
    readonly property bool playing: klangfont.state === 1

    function soundfontName(path) {
        return path.split("/").pop().replace(/\.sf[23]$/i, "")
    }

    onStatusChanged: {
        if (status === PageStatus.Active && !pageStack.nextPage(page))
            pageStack.pushAttached(Qt.resolvedUrl("ChannelsPage.qml"))
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: klangfont.playlistItems

        PullDownMenu {
            MenuItem {
                text: qsTr("Über Klangfont")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
            MenuItem {
                text: qsTr("Wiedergabeliste leeren")
                visible: klangfont.playlist.length > 0
                onClicked: Remorse.popupAction(page, qsTr("Wiedergabeliste geleert"),
                                               function() { klangfont.clearPlaylist() })
            }
            MenuItem {
                text: qsTr("Klang")
                onClicked: pageStack.push(Qt.resolvedUrl("SoundPage.qml"))
            }
            MenuItem {
                text: qsTr("MIDI-Dateien hinzufügen")
                onClicked: pageStack.push(Qt.resolvedUrl("BrowserPage.qml"))
            }
        }

        header: Column {
            width: list.width

            // ---- SoundFont pill: centred, clear of the page navigation
            // indicators in the top corners
            Item {
                width: parent.width
                height: pill.height + 2 * Theme.paddingLarge

                MouseArea {
                    id: pill
                    anchors.centerIn: parent
                    width: Math.min(pillContent.width + 2 * Theme.paddingLarge,
                                    parent.width - 2 * Theme.itemSizeMedium)
                    height: Math.max(Theme.itemSizeSmall, pillText.height + 2 * Theme.paddingMedium)
                    onClicked: pageStack.push(Qt.resolvedUrl("SoundfontPage.qml"))

                    readonly property bool down: pressed && containsMouse

                    Rectangle {
                        anchors.fill: parent
                        radius: height / 2
                        color: Theme.rgba(Theme.highlightBackgroundColor, pill.down ? 0.35 : 0.12)
                        border.width: 1
                        border.color: Theme.rgba(Theme.highlightColor, 0.3)
                    }

                    Row {
                        id: pillContent
                        anchors.centerIn: parent
                        spacing: Theme.paddingMedium
                        width: Math.min(implicitWidth, pill.parent.width - 2 * Theme.itemSizeMedium - 2 * Theme.paddingLarge)

                        Item {
                            width: Theme.iconSizeSmallPlus
                            height: width
                            anchors.verticalCenter: parent.verticalCenter
                            Icon {
                                anchors.fill: parent
                                sourceSize { width: Theme.iconSizeSmallPlus; height: Theme.iconSizeSmallPlus }
                                source: "image://theme/icon-m-sounds"
                                highlighted: pill.down
                                visible: !klangfont.loading
                            }
                            BusyIndicator {
                                anchors.centerIn: parent
                                size: BusyIndicatorSize.ExtraSmall
                                running: klangfont.loading
                            }
                        }
                        Column {
                            id: pillText
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(Math.max(nameLabel.implicitWidth, infoLabel.implicitWidth),
                                            pill.parent.width - 2 * Theme.itemSizeMedium
                                            - 2 * Theme.paddingLarge - Theme.iconSizeSmallPlus - Theme.paddingMedium)
                            Label {
                                id: nameLabel
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: klangfont.soundfonts.length > 0 ? page.soundfontName(klangfont.soundfonts[0])
                                                                      : qsTr("Keine SoundFont ausgewählt")
                                color: Theme.highlightColor
                                font.pixelSize: Theme.fontSizeSmall
                                truncationMode: TruncationMode.Fade
                            }
                            Label {
                                id: infoLabel
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                visible: text.length > 0
                                text: klangfont.loading ? qsTr("Wird geladen …")
                                    : klangfont.soundfonts.length > 1 ? qsTr("+ %n weitere SoundFont(s) im Stapel", "", klangfont.soundfonts.length - 1)
                                    : klangfont.soundfonts.length === 0 ? qsTr("Tippen, um eine SoundFont zu wählen")
                                    : ""
                                font.pixelSize: Theme.fontSizeTiny
                                color: Theme.secondaryHighlightColor
                                truncationMode: TruncationMode.Fade
                            }
                        }
                    }
                }
            }

            // ---- error banner
            BackgroundItem {
                width: parent.width
                height: errorLabel.height + 2 * Theme.paddingMedium
                visible: klangfont.errorString.length > 0
                onClicked: klangfont.clearError()
                Rectangle {
                    anchors.fill: parent
                    color: Theme.rgba(Theme.errorColor, 0.15)
                }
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

            // ---- visualization panel: tap to switch the style
            MouseArea {
                id: panel
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: Math.round(Math.min(width * 0.55, page.height * 0.28))
                onClicked: {
                    klangfont.visualStyle = (klangfont.visualStyle + 1) % 3
                    styleHint.show()
                }

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.paddingLarge
                    color: Theme.rgba(Theme.highlightBackgroundColor, panel.pressed ? 0.16 : 0.08)
                }
                Visualizer {
                    id: visualizer
                    anchors {
                        fill: parent
                        margins: Theme.paddingLarge
                    }
                    opacity: page.hasTrack ? 1 : 0.3
                }
                Label {
                    id: styleHint
                    anchors {
                        top: parent.top
                        left: parent.left
                        margins: Theme.paddingMedium
                    }
                    text: visualizer.styleNames[klangfont.visualStyle]
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.highlightColor
                    opacity: 0
                    function show() { hintAnimation.restart() }
                    SequentialAnimation {
                        id: hintAnimation
                        NumberAnimation { target: styleHint; property: "opacity"; to: 1; duration: 150 }
                        PauseAnimation { duration: 1200 }
                        NumberAnimation { target: styleHint; property: "opacity"; to: 0; duration: 400 }
                    }
                }
                Label {
                    anchors {
                        top: parent.top
                        right: parent.right
                        margins: Theme.paddingMedium
                    }
                    visible: page.playing
                    text: qsTr("%n Stimme(n)", "", klangfont.voices)
                    font.pixelSize: Theme.fontSizeTiny
                    color: Theme.secondaryHighlightColor
                }
            }

            Item { width: 1; height: Theme.paddingLarge }

            // ---- title
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                horizontalAlignment: Text.AlignHCenter
                text: klangfont.title || qsTr("Nichts ausgewählt")
                color: page.hasTrack ? Theme.highlightColor : Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeLarge
                font.family: Theme.fontFamilyHeading
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                horizontalAlignment: Text.AlignHCenter
                visible: page.hasTrack
                text: page.hasTrack
                      ? qsTr("Titel %1 von %2").arg(klangfont.currentIndex + 1).arg(klangfont.playlist.length)
                        + " · " + ((klangfont.playlistItems[klangfont.currentIndex] || {}).folder || "")
                      : ""
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                truncationMode: TruncationMode.Fade
            }

            // ---- seek bar
            Slider {
                id: positionSlider
                width: parent.width
                leftMargin: Theme.horizontalPageMargin
                rightMargin: Theme.horizontalPageMargin
                minimumValue: 0
                maximumValue: Math.max(1, klangfont.duration)
                enabled: page.hasTrack && klangfont.duration > 0
                opacity: enabled ? 1 : 0.4
                onDownChanged: if (!down) klangfont.seek(value)
                Binding {
                    target: positionSlider
                    property: "value"
                    value: klangfont.position
                    when: !positionSlider.down
                }
            }
            Item {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: elapsed.height
                Label {
                    id: elapsed
                    text: app.formatTime(positionSlider.value)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryHighlightColor
                }
                Label {
                    anchors.right: parent.right
                    text: klangfont.duration > 0 ? "-" + app.formatTime(klangfont.duration - positionSlider.value) : "–:––"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }

            Item { width: 1; height: Theme.paddingLarge }

            // ---- transport
            Item {
                width: parent.width
                height: playButton.height

                IconButton {
                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    icon.source: "image://theme/icon-m-shuffle"
                    highlighted: klangfont.shuffle || down
                    opacity: klangfont.shuffle ? 1 : 0.5
                    onClicked: klangfont.shuffle = !klangfont.shuffle
                }
                IconButton {
                    anchors {
                        right: playButton.left
                        rightMargin: Theme.paddingLarge
                        verticalCenter: parent.verticalCenter
                    }
                    icon.source: "image://theme/icon-m-previous"
                    enabled: page.hasTrack
                    onClicked: klangfont.previous()
                }
                PlayButton {
                    id: playButton
                    anchors.centerIn: parent
                    playing: page.playing
                    enabled: klangfont.playlist.length > 0 && klangfont.available
                    onClicked: klangfont.playPause()
                }
                IconButton {
                    anchors {
                        left: playButton.right
                        leftMargin: Theme.paddingLarge
                        verticalCenter: parent.verticalCenter
                    }
                    icon.source: "image://theme/icon-m-next"
                    enabled: page.hasTrack
                    onClicked: klangfont.next()
                }
                IconButton {
                    anchors {
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    icon.source: "image://theme/icon-m-repeat"
                    highlighted: klangfont.repeat || down
                    opacity: klangfont.repeat ? 1 : 0.5
                    onClicked: klangfont.repeat = !klangfont.repeat
                }
            }

            Item { width: 1; height: Theme.paddingMedium }

            // ---- gain
            Item {
                width: parent.width
                height: gainSlider.height
                Icon {
                    id: gainIcon
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://theme/icon-m-speaker-on"
                    opacity: 0.6
                }
                Slider {
                    id: gainSlider
                    anchors {
                        left: gainIcon.right
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                    leftMargin: Theme.paddingLarge
                    rightMargin: Theme.horizontalPageMargin
                    minimumValue: 0.05
                    maximumValue: 1.0
                    stepSize: 0.05
                    valueText: down ? Math.round(value * 100) + " %" : ""
                    value: klangfont.gain
                    onValueChanged: if (down) klangfont.gain = value
                    onDownChanged: if (!down) klangfont.gain = value
                }
            }

            // ---- playlist header
            SectionHeader {
                text: klangfont.playlist.length > 0
                      ? qsTr("Wiedergabeliste") + " · " + qsTr("%n Titel", "", klangfont.playlist.length)
                        + " · " + app.formatTime(klangfont.playlistDuration)
                      : qsTr("Wiedergabeliste")
            }

            // ---- empty state
            Column {
                width: parent.width
                visible: klangfont.playlist.length === 0
                spacing: Theme.paddingLarge

                Item { width: 1; height: 1 }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Noch keine MIDI-Dateien")
                    font.pixelSize: Theme.fontSizeLarge
                    color: Theme.secondaryHighlightColor
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("MIDI-Dateien hinzufügen")
                    onClicked: pageStack.push(Qt.resolvedUrl("BrowserPage.qml"))
                }
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            readonly property bool current: index === klangfont.currentIndex

            Rectangle {
                anchors.fill: parent
                visible: item.current
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.1)
            }

            Item {
                id: lead
                x: Theme.horizontalPageMargin - Theme.paddingSmall
                width: Theme.iconSizeMedium
                height: parent.height

                Label {
                    anchors.centerIn: parent
                    visible: !item.current || klangfont.state === 0
                    text: index + 1
                    font.pixelSize: Theme.fontSizeSmall
                    color: item.current ? Theme.highlightColor : Theme.secondaryColor
                }
                Icon {
                    anchors.centerIn: parent
                    visible: item.current && klangfont.state !== 0
                    source: page.playing ? "image://theme/icon-m-play" : "image://theme/icon-m-pause"
                    color: Theme.highlightColor
                }
            }

            Column {
                anchors {
                    left: lead.right
                    leftMargin: Theme.paddingMedium
                    right: durationLabel.left
                    rightMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: modelData.title
                    truncationMode: TruncationMode.Fade
                    color: item.current || item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    text: modelData.folder
                    font.pixelSize: Theme.fontSizeExtraSmall
                    truncationMode: TruncationMode.Fade
                    color: item.current || item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }

            Label {
                id: durationLabel
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: modelData.duration > 0 ? app.formatTime(modelData.duration) : ""
                font.pixelSize: Theme.fontSizeSmall
                color: item.current || item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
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
