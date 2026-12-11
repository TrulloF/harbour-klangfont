import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

CoverBackground {
    id: cover

    onStatusChanged: app.coverActive = status === Cover.Active

    Visualizer {
        id: bars
        compact: true
        anchors {
            top: parent.top
            topMargin: Theme.paddingLarge
            horizontalCenter: parent.horizontalCenter
        }
        width: parent.width - 2 * Theme.paddingLarge
        height: parent.height * 0.32
        opacity: klangfont.currentIndex >= 0 ? 1 : 0.3
    }

    Column {
        anchors {
            top: bars.bottom
            topMargin: Theme.paddingMedium
            left: parent.left
            right: parent.right
            margins: Theme.paddingLarge
        }
        spacing: Theme.paddingSmall

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: klangfont.title || "Klangfont"
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            color: Theme.highlightColor
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: klangfont.duration > 0
            text: app.formatTime(klangfont.position) + " / " + app.formatTime(klangfont.duration)
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: klangfont.loading
            text: qsTr("Lädt …")
            font.pixelSize: Theme.fontSizeExtraSmall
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
