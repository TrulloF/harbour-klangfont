.pragma library

// Colour schemes of the visualizations:
// 0 classic analyzer (green, yellow, red by level), 1 rainbow, 2 ambience

var green = "#35d45a"
var yellow = "#ffd83a"
var orange = "#ff8a2a"
var red = "#ff3b3b"

// colour for a level 0..1 on the classic scale
function classicAt(v) {
    if (v < 0.55)
        return mix(green, yellow, v / 0.55)
    if (v < 0.8)
        return mix(yellow, orange, (v - 0.55) / 0.25)
    return mix(orange, red, Math.min(1, (v - 0.8) / 0.2))
}

// hue from red (bass / channel 1) to violet
function rainbow(index, count) {
    return Qt.hsla(0.8 * index / Math.max(1, count - 1), 0.85, 0.58, 1)
}

function mix(a, b, t) {
    var ca = Qt.darker(a, 1.0), cb = Qt.darker(b, 1.0)
    return Qt.rgba(ca.r + (cb.r - ca.r) * t, ca.g + (cb.g - ca.g) * t,
                   ca.b + (cb.b - ca.b) * t, 1)
}
