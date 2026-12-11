import QtQuick 2.0
import Sailfish.Silica 1.0
import "Palette.js" as Palette

// 32 logarithmic frequency bands (40 Hz – 16 kHz) with falling peak marks
Item {
    id: spectrum

    property real barSpacing: Math.max(1, Theme.paddingSmall / 2)
    readonly property int count: 32
    readonly property real barWidth: (width - (count - 1) * barSpacing) / count
    readonly property real capHeight: Math.max(2, Math.round(Theme.paddingSmall / 2))
    readonly property int scheme: klangfont.colorScheme

    Repeater {
        model: spectrum.count
        Item {
            id: band
            x: index * (spectrum.barWidth + spectrum.barSpacing)
            width: spectrum.barWidth
            height: spectrum.height

            readonly property real value: klangfont.spectrum.length > index ? klangfont.spectrum[index] : 0
            readonly property real peak: klangfont.spectrumPeaks.length > index ? klangfont.spectrumPeaks[index] : 0
            readonly property color hue: Palette.rainbow(index, spectrum.count)
            readonly property real barHeight: height - spectrum.capHeight * 2

            Rectangle {
                anchors.fill: parent
                radius: Math.min(width / 2, Theme.paddingSmall)
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.06)
            }
            LevelFill {
                anchors.bottom: parent.bottom
                width: parent.width
                height: band.barHeight
                value: band.value
                radius: Math.min(width / 2, Theme.paddingSmall)
                rainbowColor: band.hue
            }
            Rectangle {
                width: parent.width
                height: spectrum.capHeight
                radius: height / 2
                y: band.barHeight * (1 - band.peak)
                visible: band.peak > 0
                color: spectrum.scheme === 0 ? Palette.classicAt(band.peak)
                     : spectrum.scheme === 1 ? Qt.lighter(band.hue, 1.4)
                     : Theme.secondaryHighlightColor
            }
        }
    }
}
