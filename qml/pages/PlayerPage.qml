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

    // the model is replaced as a whole: keep the scroll position
    function removeTrack(index) {
        var y = list.contentY
        klangfont.removeFile(index)
        list.contentY = Math.max(list.originY, Math.min(y, list.originY + list.contentHeight - list.height))
    }

    function showCurrentTrack() {
        if (page.hasTrack && !list.moving)
            list.positionViewAtIndex(klangfont.currentIndex, ListView.Contain)
    }

    Connections {
        target: klangfont
        onCurrentIndexChanged: page.showCurrentTrack()
    }

    onStatusChanged: {
        if (status === PageStatus.Active && !pageStack.nextPage(page))
            pageStack.pushAttached(Qt.resolvedUrl("ChannelsPage.qml"))
    }

    // Only carries the pulley menu, so it can be pulled from the whole page.
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: height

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

        // The player stays in place, only the playlist scrolls: below the player
        // in portrait, next to it in landscape (with the SoundFont on top of it).
        Column {
            id: playerTop
            anchors.right: parent.right
            width: page.isLandscape ? list.width : page.width

            // ---- SoundFont pill: centred, clear of the page navigation
            // indicators in the top corners
            Item {
                width: parent.width
                height: pill.height + 2 * Theme.paddingMedium

                MouseArea {
                    id: pill
                    anchors.centerIn: parent
                    width: Math.min(pillContent.width + 2 * Theme.paddingLarge,
                                    parent.width - 2 * Theme.itemSizeMedium)
                    height: Theme.itemSizeSmall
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
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, pill.parent.width - 2 * Theme.itemSizeMedium
                                            - 2 * Theme.paddingLarge - Theme.iconSizeSmallPlus - Theme.paddingMedium)
                            // "+2": two more SoundFonts below the top one in the stack
                            text: klangfont.loading ? qsTr("Wird geladen …")
                                : klangfont.soundfonts.length === 0 ? qsTr("Keine SoundFont ausgewählt")
                                : page.soundfontName(klangfont.soundfonts[0])
                                  + (klangfont.soundfonts.length > 1 ? " +" + (klangfont.soundfonts.length - 1) : "")
                            color: pill.down ? Theme.highlightColor : Theme.primaryColor
                            font.pixelSize: Theme.fontSizeSmall
                            truncationMode: TruncationMode.Fade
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
        }

        Column {
            id: player
            anchors {
                top: page.isLandscape ? parent.top : playerTop.bottom
                topMargin: page.isLandscape ? Theme.paddingLarge : 0
            }
            width: page.isLandscape ? Math.round(page.width / 2) : page.width

            // ---- visualization panel: tap to switch the style
            MouseArea {
                id: panel
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                // takes what the controls leave over; portrait keeps at least
                // three rows of the playlist visible
                readonly property real available: page.height - controls.height
                                                  - (page.isLandscape ? 2 * Theme.paddingLarge
                                                                      : playerTop.height + listHeader.height
                                                                        + 3 * Theme.itemSizeMedium)
                height: Math.round(Math.max(0, Math.min(width * 0.3, page.isLandscape ? available : page.height * 0.16,
                                                        available)))
                visible: height >= Theme.itemSizeSmall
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

            Column {
                id: controls
                width: parent.width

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
            }
        }

        SectionHeader {
            id: listHeader
            anchors {
                top: page.isLandscape ? playerTop.bottom : player.bottom
                right: parent.right
                rightMargin: Theme.horizontalPageMargin
            }
            width: list.width - 2 * Theme.horizontalPageMargin
            text: klangfont.playlist.length > 0
                  ? qsTr("Wiedergabeliste") + " · " + qsTr("%n Titel", "", klangfont.playlist.length)
                    + " · " + app.formatTime(klangfont.playlistDuration)
                  : qsTr("Wiedergabeliste")
        }

        // ---- empty state
        Column {
            anchors.centerIn: list
            width: list.width
            visible: klangfont.playlist.length === 0
            spacing: Theme.paddingLarge

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Noch keine MIDI-Dateien")
                font.pixelSize: Theme.fontSizeLarge
                color: Theme.secondaryHighlightColor
                wrapMode: Text.Wrap
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("MIDI-Dateien hinzufügen")
                onClicked: pageStack.push(Qt.resolvedUrl("BrowserPage.qml"))
            }
        }

        SilicaListView {
            id: list
            anchors {
                top: listHeader.bottom
                bottom: parent.bottom
                right: parent.right
            }
            width: page.isLandscape ? page.width - player.width : page.width
            clip: true
            // an empty list would swallow taps on the button of the empty state
            visible: klangfont.playlist.length > 0
            model: klangfont.playlistItems
            Component.onCompleted: page.showCurrentTrack()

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
                        onClicked: page.removeTrack(index)
                    }
                }
            }

            VerticalScrollDecorator { }
        }
    }
}
