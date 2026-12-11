import QtQuick 2.0
import Sailfish.Silica 1.0
import "Palette.js" as Palette

// 16 vertical bars, one per MIDI channel, driven by klangfont.levels
Item {
    id: bars

    property real barSpacing: Theme.paddingSmall
    property bool showNumbers: false
    readonly property real barWidth: (width - 15 * barSpacing) / 16

    Repeater {
        model: 16
        Item {
            id: column
            x: index * (bars.barWidth + bars.barSpacing)
            width: bars.barWidth
            height: bars.height

            readonly property real level: klangfont.levels.length > index ? klangfont.levels[index] : 0
            readonly property bool used: klangfont.channels.length > index && klangfont.channels[index].used
            readonly property color tint: index === 9 ? Theme.secondaryHighlightColor : Theme.highlightColor

            Rectangle {
                id: track
                anchors {
                    top: parent.top
                    bottom: number.visible ? number.top : parent.bottom
                    bottomMargin: number.visible ? Theme.paddingSmall : 0
                }
                width: parent.width
                radius: width / 2
                color: Theme.rgba(Theme.highlightBackgroundColor, column.used ? 0.14 : 0.06)

                LevelFill {
                    anchors.fill: parent
                    value: column.level > 0 ? column.level : (column.used ? Math.min(0.08, width / Math.max(1, height)) : 0)
                    opacity: column.level > 0 ? 0.55 + 0.45 * column.level : 0.4
                    radius: width / 2
                    baseColor: column.tint
                    rainbowColor: Palette.rainbow(index, 16)
                    Behavior on value { NumberAnimation { duration: 80; easing.type: Easing.OutQuad } }
                }
            }

            Label {
                id: number
                visible: bars.showNumbers
                anchors {
                    bottom: parent.bottom
                    horizontalCenter: parent.horizontalCenter
                }
                text: index + 1
                font.pixelSize: Theme.fontSizeTiny
                color: column.used ? Theme.secondaryHighlightColor : Theme.secondaryColor
                opacity: column.used ? 1 : 0.5
            }
        }
    }
}
