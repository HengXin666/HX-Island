// WeatherIcon: 岛仔's coloured weather icon (daozai src/weather_ui.rs icon_shapes, ported in dzweather.js), centred in a
// size×size box; the glow of the big icons spills past the box like 岛仔's does. `kind` is one of DzWeather.KINDS
// (DzWeather.kind(code, day) / DzWeather.kindOfGlyph(card icon)); `t` < 0 draws the static icon, t ≥ 0 the animated
// one at that time (seconds). `nightShower` draws hourly.rs's small night-shower cloud instead.
//   WeatherIcon { kind: DzWeather.kindOfGlyph(card.icon); size: 15 }
import QtQuick
import "dzweather.js" as DzWeather

Item {
    id: root
    property string kind: "cloud"
    property real size: 16
    property real t: -1
    property bool nightShower: false
    width: size
    height: size

    Canvas {
        id: cv
        readonly property real pad: Math.ceil(root.size * 0.35) + 2
        x: -pad; y: -pad
        width: root.size + 2 * pad
        height: root.size + 2 * pad
        antialiasing: true
        renderStrategy: Canvas.Immediate
        onPaint: {
            const g = getContext("2d")
            g.reset()
            const c = width / 2
            if (root.nightShower) DzWeather.paintNightShower(g, c, c)
            else DzWeather.paint(g, c, c, root.size, root.kind, root.t >= 0 ? root.t : null)
        }
    }
    onKindChanged: cv.requestPaint()
    onSizeChanged: cv.requestPaint()
    onTChanged: cv.requestPaint()
    onNightShowerChanged: cv.requestPaint()
}
