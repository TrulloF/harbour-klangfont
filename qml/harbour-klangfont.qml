import QtQuick 2.0
import Sailfish.Silica 1.0
import Nemo.KeepAlive 1.2
import Amber.Mpris 1.0
import "pages"
import "components"

ApplicationWindow {
    id: app

    property bool coverActive

    FileActions { id: fileActions } // copy, move, delete

    // channel meters only while something shows them
    Binding {
        target: klangfont
        property: "visualize"
        value: Qt.application.state === Qt.ApplicationActive || app.coverActive
    }

    function formatTime(seconds) {
        var s = Math.max(0, Math.floor(seconds))
        var m = Math.floor(s / 60)
        s = s % 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }

    initialPage: Component { PlayerPage { } }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations

    // keep the device awake while playing with the display off
    KeepAlive {
        enabled: klangfont.state === 1
    }

    MprisPlayer {
        serviceName: "harbour-klangfont"
        identity: "Klangfont"
        desktopEntry: "harbour-klangfont"
        canControl: true
        canPlay: klangfont.playlist.length > 0 && klangfont.state !== 1
        canPause: klangfont.state === 1
        canGoNext: klangfont.currentIndex + 1 < klangfont.playlist.length || klangfont.repeat || klangfont.shuffle
        canGoPrevious: klangfont.currentIndex >= 0
        canSeek: false
        playbackStatus: klangfont.state === 1 ? Mpris.Playing
                      : klangfont.state === 2 ? Mpris.Paused : Mpris.Stopped
        metaData.title: klangfont.title
        metaData.contributingArtist: "Klangfont"

        onPlayRequested: if (klangfont.state !== 1) klangfont.playPause()
        onPauseRequested: if (klangfont.state === 1) klangfont.playPause()
        onPlayPauseRequested: klangfont.playPause()
        onStopRequested: klangfont.stop()
        onNextRequested: klangfont.next()
        onPreviousRequested: klangfont.previous()
    }

    // MIDI files opened from another app (file manager, "Open with") while
    // Klangfont runs: bring Klangfont to the front and play them.
    Connections {
        target: openRequests
        onOpenRequested: {
            app.activate()
            klangfont.addFiles(files, true)
        }
    }

    Component.onCompleted: {
        var startFiles = openRequests.takePending()
        if (startFiles.length > 0)
            klangfont.addFiles(startFiles, true)
    }
}
