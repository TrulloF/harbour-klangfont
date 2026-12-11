import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components/Palette.js" as Palette

Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list
        anchors.fill: parent
        model: klangfont.channels

        header: PageHeader {
            title: qsTr("Kanäle")
            description: klangfont.state === 1 ? qsTr("%n Stimme(n) aktiv", "", klangfont.voices)
                                               : klangfont.title
        }

        ViewPlaceholder {
            enabled: klangfont.currentIndex < 0
            text: qsTr("Nichts ausgewählt")
            hintText: qsTr("Hier erscheinen die Instrumente der MIDI-Kanäle.")
        }

        delegate: Item {
            id: row
            width: list.width
            height: Theme.itemSizeMedium
            visible: klangfont.currentIndex >= 0

            readonly property real level: klangfont.levels.length > index ? klangfont.levels[index] : 0
            readonly property color tint: modelData.drums ? Theme.secondaryHighlightColor : Theme.highlightColor

            opacity: modelData.used ? 1 : 0.4

            Rectangle {
                id: badge
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeMedium
                height: width
                radius: width / 2
                color: Theme.rgba(row.tint, 0.1 + 0.5 * row.level)
                border.width: 1
                border.color: Theme.rgba(row.tint, modelData.used ? 0.6 : 0.2)
                Label {
                    anchors.centerIn: parent
                    text: modelData.channel
                    font.pixelSize: Theme.fontSizeSmall
                    color: modelData.used ? row.tint : Theme.secondaryColor
                }
            }

            Column {
                anchors {
                    left: badge.right
                    leftMargin: Theme.paddingLarge
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                spacing: Theme.paddingSmall / 2

                Label {
                    width: parent.width
                    text: modelData.name || "–"
                    color: modelData.used ? Theme.highlightColor : Theme.primaryColor
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: (modelData.drums ? qsTr("Schlagzeug") + " · " : "")
                          + (modelData.program >= 0 ? qsTr("Bank %1 · Programm %2").arg(modelData.bank).arg(modelData.program + 1) : "")
                          + (modelData.soundfont ? " · " + modelData.soundfont : "")
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    truncationMode: TruncationMode.Fade
                }
                Rectangle {
                    width: parent.width
                    height: Math.max(2, Math.round(Theme.paddingSmall / 2))
                    radius: height / 2
                    color: Theme.rgba(Theme.highlightBackgroundColor, 0.12)
                    Rectangle {
                        height: parent.height
                        radius: parent.radius
                        width: parent.width * row.level
                        color: klangfont.colorScheme === 0 ? Palette.classicAt(row.level)
                             : klangfont.colorScheme === 1 ? Palette.rainbow(index, 16) : row.tint
                        Behavior on width { NumberAnimation { duration: 80 } }
                    }
                }
            }
        }

        VerticalScrollDecorator { }
    }
}
