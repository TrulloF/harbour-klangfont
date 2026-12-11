import QtQuick 2.0
import Sailfish.Silica 1.0

CoverBackground {
    Column {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.paddingLarge
        spacing: Theme.paddingMedium

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            source: "image://theme/icon-l-music"
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: klangfont.title || "Klangfont"
            wrapMode: Text.Wrap
            maximumLineCount: 3
            truncationMode: TruncationMode.Fade
            color: Theme.highlightColor
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: klangfont.duration > 0
            text: app.formatTime(klangfont.position) + " / " + app.formatTime(klangfont.duration)
            font.pixelSize: Theme.fontSizeSmall
            color: Theme.secondaryColor
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: klangfont.loading
            text: qsTr("Lädt …")
            font.pixelSize: Theme.fontSizeSmall
            color: Theme.secondaryColor
        }
    }

    CoverActionList {
        enabled: klangfont.playlist.length > 0
        CoverAction {
            iconSource: klangfont.state === 1 ? "image://theme/icon-cover-pause" : "image://theme/icon-cover-play"
            onTriggered: klangfont.playPause()
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-next-song"
            onTriggered: klangfont.next()
        }
    }
}
