import QtQuick 2.0
import Sailfish.Silica 1.0

MouseArea {
    id: button

    property bool playing
    readonly property bool down: pressed && containsMouse

    width: Theme.itemSizeExtraLarge
    height: width

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.rgba(Theme.highlightBackgroundColor, button.down ? 0.6 : 0.3)
        opacity: button.enabled ? 1 : 0.4
        border.width: Math.max(1, Math.round(Theme.paddingSmall / 3))
        border.color: Theme.rgba(Theme.highlightColor, 0.5)
    }
    Icon {
        anchors.centerIn: parent
        source: button.playing ? "image://theme/icon-l-pause" : "image://theme/icon-l-play"
        highlighted: button.down
        opacity: button.enabled ? 1 : 0.4
    }
}
