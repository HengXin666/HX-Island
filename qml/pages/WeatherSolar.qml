// WeatherSolar: the weather page's 日出日落 view, as 岛仔's: when the sun sets (or rises) next as the big figure, the
// day's arc with the sun on it by day and the moon over it by night, sunrise / midpoint / sunset under it, and the whole
// day as a bar (night, daylight, night) with now on it. 返回天气, or a tap anywhere, asks to go back.
//   WeatherSolar { page: weatherPage; onBack: view = "now" }
import QtQuick
import QtQuick.Shapes
import HxUi

Item {
    id: solarView
    objectName: "weatherSolar"
    required property Item page // the WeatherPage: its data, type scale and colours
    signal back()
    readonly property real rise: page.detail.sunrise || 0
    readonly property real set: page.detail.sunset || 0
    readonly property bool known: rise > 0 && set > rise
    // the island has no clock running while open: "now" is when the view is made
    property real at: Date.now()
    readonly property real midnight: { const d = new Date(at); d.setHours(0, 0, 0, 0); return d.getTime() }
    // today's times: a cached reply's sunrise / sunset moved onto today's date
    function today(ms) { const d = new Date(ms); return midnight + ((d.getHours() * 60 + d.getMinutes()) * 60 + d.getSeconds()) * 1000 }
    readonly property real r: known ? today(rise) : 0
    readonly property real s: known ? today(set) : 0
    readonly property string phase: !known ? "unknown" : at < r ? "before" : at < s ? "day" : "after"
    readonly property real dayMs: s - r
    readonly property real sunAt: phase === "day" ? (at - r) / Math.max(1, dayMs) : 0.5

    MouseArea { anchors.fill: parent; onClicked: solarView.back() }
    Rectangle { // 返回天气
        id: back
        objectName: "weatherBack"
        height: 24; width: backRow.implicitWidth + 20
        radius: 12
        color: page.tile
        Row {
            id: backRow
            anchors.centerIn: parent
            spacing: 3
            Icon { anchors.verticalCenter: parent.verticalCenter; name: "chevron-left"; size: 14; strokeWidth: 2.4; color: "#ffffff" }
            Text { anchors.verticalCenter: parent.verticalCenter; text: "返回天气"; color: "#ffffff"; font.pixelSize: 13 }
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: solarView.back() }
    }
    Column {
        y: back.height + 6
        width: arc.x - 12
        spacing: 0
        Text {
            width: parent.width
            text: solarView.phase === "before" ? "今日日出" : solarView.phase === "day" ? "今日日落" : solarView.phase === "after" ? "今日已日落" : "日出日落"
            color: "#c7c7cc"
            font.pixelSize: page.captionSize
            elide: Text.ElideRight
        }
        Text {
            objectName: "weatherSolarTime"
            width: parent.width
            height: 38
            verticalAlignment: Text.AlignVCenter
            text: page.clock(solarView.phase === "before" ? solarView.r : solarView.s)
            color: "#ffffff"
            font.pixelSize: 34
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
    Row { // the place, top right
        anchors.right: parent.right
        y: 4
        spacing: 3
        layoutDirection: Qt.RightToLeft
        Text {
            width: Math.min(implicitWidth, 170)
            text: page.detail.place || (page.card && page.card.title) || ""
            color: "#e5e5ea"
            font.pixelSize: 13
            elide: Text.ElideRight
        }
        Icon { anchors.verticalCenter: parent.verticalCenter; name: "map-pin"; size: 13; strokeWidth: 2.2; color: "#e5e5ea" }
    }

    Item { // the day's arc: sunrise left, sunset right, the sun on it by day, the moon over it by night
        id: arc
        x: parent.width * 0.44
        y: 24
        width: parent.width - x - 4
        height: 34
        readonly property real base: height
        function px(t) { return 6 + t * (width - 12) }
        function py(t) { return base - Math.sin(Math.PI * t) * (height - 6) }
        Rectangle { y: arc.base; width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.3) }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: Qt.rgba(1, 1, 1, 0.75); strokeWidth: 1.5
                strokeStyle: ShapePath.DashLine; dashPattern: [2, 2]
                fillColor: Qt.rgba(1, 1, 1, 0.05)
                PathPolyline { path: Array.from({ length: 33 }, (_, i) => Qt.point(arc.px(i / 32), arc.py(i / 32))) }
            }
        }
        Rectangle { x: arc.px(0) - 4; y: arc.base - 4; width: 8; height: 8; radius: 4; color: "#aeaeb2" }
        Rectangle { x: arc.px(1) - 4; y: arc.base - 4; width: 8; height: 8; radius: 4; color: "#aeaeb2" }
        Rectangle { // the sun
            visible: solarView.phase === "day"
            x: arc.px(solarView.sunAt) - 7; y: arc.py(solarView.sunAt) - 7
            width: 14; height: 14; radius: 7
            color: page.sunInk
        }
        WeatherGlyph {
            visible: solarView.phase !== "day"
            x: arc.px(0.5) - 8; y: 6
            name: "moon"; size: 16
        }
    }
    Repeater { // the arc's three times
        model: [
            { t: 0, l: "日出", v: solarView.known ? page.clock(solarView.r) : "–" },
            { t: 0.5, l: "中点", v: solarView.known ? page.clock((solarView.r + solarView.s) / 2) : "–" },
            { t: 1, l: "日落", v: solarView.known ? page.clock(solarView.s) : "–" }
        ]
        Text {
            required property var modelData
            x: Math.max(arc.x - 6, Math.min(page.width - width, arc.x + arc.px(modelData.t) - width / 2))
            y: arc.y + arc.base + 5
            text: modelData.l + " <b>" + modelData.v + "</b>"
            textFormat: Text.StyledText
            color: "#ffffff"
            font.pixelSize: 12
            font.features: { "tnum": 1 }
        }
    }

    Item { // the whole day: night, daylight, night; now on it
        id: dayBar
        y: parent.height - 26
        width: parent.width
        height: 26
        readonly property real dayLen: 24 * 3600 * 1000
        function fx(ms) { return Math.max(0, Math.min(1, (ms - solarView.midnight) / dayLen)) * width }
        Text {
            text: "白昼 " + (solarView.known ? page.span(solarView.dayMs) : "–")
            color: "#c7c7cc"; font.pixelSize: page.captionSize
        }
        Text {
            anchors.right: parent.right
            text: "夜晚 " + (solarView.known ? page.span(dayBar.dayLen - solarView.dayMs) : "–")
            color: "#c7c7cc"; font.pixelSize: page.captionSize
        }
        Rectangle {
            id: track
            y: 19; width: parent.width; height: 6; radius: 3
            color: "#2d3761"
            clip: true
            Rectangle {
                visible: solarView.known
                x: dayBar.fx(solarView.r); width: dayBar.fx(solarView.s) - x
                height: parent.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#ff8a4c" }
                    GradientStop { position: 0.5; color: "#ffd36b" }
                    GradientStop { position: 1; color: "#ff8a4c" }
                }
            }
        }
        Rectangle {
            x: dayBar.fx(solarView.at) - 6; y: track.y + 3 - 6
            width: 12; height: 12; radius: 6
            color: "#ffffff"
            border.width: 2; border.color: "#000000"
        }
    }
}
