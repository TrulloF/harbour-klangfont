import QtQuick 2.0
import Sailfish.Silica 1.0

// Slider bound to one entry of klangfont.effects, applied live while dragging
Slider {
    id: slider

    property string key
    property int decimals: 2
    property string unit

    width: parent ? parent.width : implicitWidth
    valueText: value.toFixed(decimals) + (unit ? " " + unit : "")
    onValueChanged: if (down) klangfont.setEffect(key, value)
    onDownChanged: if (!down) klangfont.setEffect(key, value)

    Binding {
        target: slider
        property: "value"
        value: klangfont.effects[slider.key]
        when: !slider.down
    }
}
