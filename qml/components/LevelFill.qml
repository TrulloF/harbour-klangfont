import QtQuick 2.0
import Sailfish.Silica 1.0
import "Palette.js" as Palette

// A vertical bar filled from the bottom up to "value".
// Classic scheme: the colour scale spans the whole bar, so higher levels
// reveal yellow and red, as on a hardware analyzer.
Item {
    id: fill

    property real value
    property int scheme: klangfont.colorScheme
    property color baseColor: Theme.highlightColor   // ambience scheme
    property color rainbowColor: Theme.highlightColor
    property real radius: 0

    Item {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: Math.max(fill.radius * 2, fill.height * fill.value)
        visible: fill.value > 0
        clip: true

        Rectangle {
            anchors.bottom: parent.bottom
            width: fill.width
            height: fill.height
            radius: fill.radius
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: fill.scheme === 0 ? Palette.red
                         : fill.scheme === 1 ? Qt.lighter(fill.rainbowColor, 1.35) : fill.baseColor
                }
                GradientStop {
                    position: 0.22
                    color: fill.scheme === 0 ? Palette.orange
                         : fill.scheme === 1 ? fill.rainbowColor : fill.baseColor
                }
                GradientStop {
                    position: 0.45
                    color: fill.scheme === 0 ? Palette.yellow
                         : fill.scheme === 1 ? fill.rainbowColor : Theme.rgba(fill.baseColor, 0.8)
                }
                GradientStop {
                    position: 1.0
                    color: fill.scheme === 0 ? Palette.green
                         : fill.scheme === 1 ? Qt.darker(fill.rainbowColor, 1.7) : Theme.rgba(fill.baseColor, 0.35)
                }
            }
        }
    }
}
