import QtQuick 2.0
import Sailfish.Silica 1.0

// shows klangfont.visualStyle: 0 channels, 1 spectrum, 2 oscilloscope
Item {
    id: visualizer

    property bool compact: false
    readonly property var styleNames: [qsTr("Kanäle"), qsTr("Spektrum"), qsTr("Oszilloskop")]

    Loader {
        id: loader
        anchors.fill: parent
        sourceComponent: klangfont.visualStyle === 1 ? spectrumComponent
                       : klangfont.visualStyle === 2 ? scopeComponent : channelsComponent
        onLoaded: fadeIn.restart()
        NumberAnimation {
            id: fadeIn
            target: loader.item
            property: "opacity"
            from: 0; to: 1
            duration: 250
        }
    }

    Component {
        id: channelsComponent
        ChannelBars {
            showNumbers: !visualizer.compact
            barSpacing: visualizer.compact ? Math.max(1, Theme.paddingSmall / 2) : Theme.paddingSmall
        }
    }
    Component {
        id: spectrumComponent
        SpectrumBars {
            barSpacing: visualizer.compact ? 1 : Math.max(1, Theme.paddingSmall / 2)
        }
    }
    Component {
        id: scopeComponent
        Oscilloscope {
            lineWidth: visualizer.compact ? 2 : Math.max(2, Theme.paddingSmall / 2)
        }
    }
}
