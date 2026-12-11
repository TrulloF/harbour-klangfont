import QtQuick 2.0
import Sailfish.Silica 1.0
import "Palette.js" as Palette

// waveform of the rendered audio (mono mix, triggered, automatic gain)
Canvas {
    id: scope

    property color lineColor: Theme.highlightColor
    property real lineWidth: Math.max(2, Theme.paddingSmall / 2)

    renderStrategy: Canvas.Cooperative

    Connections {
        target: klangfont
        onLevelsChanged: scope.requestPaint()
        onColorSchemeChanged: scope.requestPaint()
    }

    function strokeFor(ctx, alpha) {
        var scheme = klangfont.colorScheme
        if (scheme === 2)
            return Theme.rgba(scope.lineColor, alpha)
        var g
        if (scheme === 0) {
            // green around the centre line, red at full amplitude
            g = ctx.createLinearGradient(0, 0, 0, height)
            var stops = [[0.0, Palette.red], [0.15, Palette.orange], [0.3, Palette.yellow],
                         [0.5, Palette.green], [0.7, Palette.yellow], [0.85, Palette.orange],
                         [1.0, Palette.red]]
            for (var i = 0; i < stops.length; ++i)
                g.addColorStop(stops[i][0], Theme.rgba(stops[i][1], alpha))
        } else {
            g = ctx.createLinearGradient(0, 0, width, 0)
            for (var j = 0; j <= 6; ++j)
                g.addColorStop(j / 6, Theme.rgba(Palette.rainbow(j, 7), alpha))
        }
        return g
    }

    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)

        // centre line
        ctx.strokeStyle = Theme.rgba(Theme.highlightBackgroundColor, 0.25)
        ctx.lineWidth = 1
        ctx.beginPath()
        ctx.moveTo(0, height / 2)
        ctx.lineTo(width, height / 2)
        ctx.stroke()

        var data = klangfont.waveform
        if (!data || data.length < 2)
            return
        var mid = height / 2
        var amp = height / 2 - lineWidth
        var dx = width / (data.length - 1)

        // soft glow, then the line itself
        for (var pass = 0; pass < 2; ++pass) {
            ctx.strokeStyle = scope.strokeFor(ctx, pass === 0 ? 0.25 : 1.0)
            ctx.lineWidth = pass === 0 ? lineWidth * 3 : lineWidth
            ctx.lineJoin = "round"
            ctx.beginPath()
            ctx.moveTo(0, mid - data[0] * amp)
            for (var i = 1; i < data.length; ++i)
                ctx.lineTo(i * dx, mid - data[i] * amp)
            ctx.stroke()
        }
    }
}
