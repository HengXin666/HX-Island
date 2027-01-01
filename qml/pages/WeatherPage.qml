// WeatherPage: the 天气预报 page, as 岛仔's weather page in the island's 440x110 content area. It has four views,
// one at a time, since the island does not grow:
//   now    the glyph, the temperature as the page's one big figure, what it is like with today's high / low and the
//          place on the left; feels like, humidity, wind and sunrise / sunset as a 2x2 block of tiles on the right
//   days   the next seven days: today on a lifted column, day and date, glyph, high over low with the two lines
//   hours  the next ten hours: hour, glyph, temperature on its line, chance of rain
//   solar  日出日落: when the sun sets (or rises) next as the big figure, the day's arc with the sun or the moon on it,
//          and the whole day as a bar with daylight in the middle and now on it
// A tap on the now side goes to the days, on the days to the hours, on the hours back; the sun tile opens solar and
// 返回天气 (or a tap) closes it. The data is card.detail from the weather provider; a failed read, or one over an hour
// old, says so in the warning colour.
//   WeatherPage { card: activity }
import QtQuick
import QtQuick.Shapes
import HxUi

Item {
    id: root
    objectName: "weatherPage"
    implicitWidth: 440 // the island's content area; the frame sizes the page to it
    implicitHeight: 110
    property var card
    readonly property var detail: card && card.detail ? card.detail : ({})
    readonly property var now: detail.now || ({})
    readonly property var days: (detail.days || []).slice(0, 7)
    readonly property var today: days.length ? days[0] : ({})
    readonly property int hourCount: 10
    readonly property var hours: {
        const t = Date.now() - 3600 * 1000
        return (detail.hours || []).filter(h => h.at > t).slice(0, hourCount)
    }
    // "days", "hours" or "solar" in a fixture opens the page there
    property string view: ["days", "hours", "solar"].indexOf(detail.view) >= 0 ? detail.view : "now"
    readonly property var titleParts: view === "solar" ? ["日出", "日落"] : ["天气", "预报"]
    readonly property color accent: view === "solar" ? sunInk : "#5ac8fa"
    // the island has no clock running while open; "over an hour old" is judged when the page is made
    readonly property bool stale: !!detail.failed || (card && card.updatedAt > 0 && Date.now() - card.updatedAt > 3600 * 1000)

    // the island's type scale (spec §4): figure 44, title 16, body 14, caption 12 in grey
    readonly property int figure: 44
    readonly property int titleSize: 16
    readonly property int bodySize: 14
    readonly property int captionSize: Theme.fontSmall
    readonly property color grey: "#8e8e93"
    readonly property color tile: "#2c2c2e"
    readonly property color sunInk: "#ffc93c"
    readonly property color warm: "#f5b53f" // the highs
    readonly property color cool: "#4ba3f7" // the lows, rain
    readonly property string weekdays: "日一二三四五六"

    function deg(v) { return v === undefined || v === null || isNaN(v) ? "–" : Math.round(v) + "°" }
    function clock(ms) { return ms > 0 ? Qt.formatTime(new Date(ms), "hh:mm") : "–" }
    function dayName(i, ms) { return i === 0 ? "今天" : i === 1 ? "明天" : "周" + weekdays[new Date(ms).getDay()] }
    function dateText(ms) { const d = new Date(ms); return String(d.getMonth() + 1).padStart(2, "0") + "/" + String(d.getDate()).padStart(2, "0") }
    function hourName(i, ms) { return i === 0 ? "现在" : String(new Date(ms).getHours()).padStart(2, "0") + ":00" }
    function span(ms) { const m = Math.round(ms / 60000); return Math.floor(m / 60) + "小时" + (m % 60) + "分" }
    function next() { view = view === "now" ? (days.length ? "days" : "now") : view === "days" ? (hours.length ? "hours" : "now") : "now" }

    // ---- now: the big figure left, the tiles right ----
    Loader { // only the view shown is made
        active: root.view === "now"
        anchors.fill: parent
        sourceComponent: Item {
            id: nowView
            MouseArea { // the left side: on to the days
                width: tiles.x; height: parent.height
                cursorShape: Qt.PointingHandCursor
                onClicked: root.next()
            }
            WeatherGlyph {
                id: bigGlyph
                x: 6
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: -4
                name: root.now.icon || (root.card && root.card.icon) || "cloud"
                size: 56
            }
            Column {
                x: bigGlyph.x + bigGlyph.width + 14
                width: tiles.x - x - 10
                anchors.verticalCenter: parent.verticalCenter
                spacing: 0
                Text {
                    objectName: "weatherTemp"
                    width: parent.width
                    text: root.deg(root.now.temp) !== "–" ? root.deg(root.now.temp) : (root.card && root.card.value) || "–"
                    color: "#ffffff"
                    font.pixelSize: root.figure
                    font.weight: Font.Bold
                    font.features: { "tnum": 1 }
                    fontSizeMode: Text.HorizontalFit // -38° stays whole
                    minimumPixelSize: 26
                    height: 48
                    verticalAlignment: Text.AlignVCenter
                }
                Item { // what it is like, then today's high / low while there is room for it
                    id: line
                    width: parent.width
                    height: 22
                    Text {
                        id: desc
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, line.width)
                        text: root.now.text || ""
                        color: "#ffffff"
                        font.pixelSize: root.titleSize
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text {
                        x: desc.width + 8
                        width: line.width - x
                        anchors.baseline: desc.baseline
                        visible: root.days.length > 0 && width >= implicitWidth
                        text: root.deg(root.today.max) + " / " + root.deg(root.today.min)
                        color: "#c7c7cc"
                        font.pixelSize: root.bodySize
                        font.features: { "tnum": 1 }
                    }
                }
                Row {
                    width: parent.width
                    height: 22
                    spacing: 3
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "map-pin"; size: 14; color: "#c7c7cc"; strokeWidth: 2.2 }
                    Text {
                        objectName: "weatherPlace"
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width - 17 - (root.stale ? staleMark.width + 6 : 0))
                        text: root.detail.place || (root.card && root.card.title) || "天气"
                        color: "#e5e5ea"
                        font.pixelSize: root.bodySize
                        elide: Text.ElideRight
                    }
                    Text { // a read that failed or is over an hour old
                        id: staleMark
                        visible: root.stale
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.detail.failed ? "未更新" : "旧数据"
                        color: Theme.warning
                        font.pixelSize: root.captionSize
                    }
                }
            }

            Grid {
                id: tiles
                objectName: "weatherTiles"
                x: parent.width - width
                anchors.verticalCenter: parent.verticalCenter
                columns: 2
                spacing: 6
                Repeater {
                    model: [
                        { g: "thermometer", tint: "#ff9f43", label: "体感", v: root.deg(root.now.feels) },
                        { g: "droplet", tint: root.cool, label: "湿度", v: root.now.humidity !== undefined ? root.now.humidity + "%" : "–" },
                        { g: "wind", tint: "#5ac8fa", label: root.now.windText || "风速", v: root.now.wind !== undefined ? Math.round(root.now.wind) + " km/h" : "–" },
                        { g: "sunrise", tint: root.sunInk, label: "日出 " + root.clock(root.detail.sunrise), v: "日落 " + root.clock(root.detail.sunset), sun: true }
                    ]
                    Rectangle {
                        id: cell
                        required property var modelData
                        width: 126; height: 50
                        radius: 12
                        // the sun tile in 岛仔's warm wash: it opens 日出日落
                        color: modelData.sun ? "#2e2410" : root.tile
                        Icon {
                            id: cellGlyph
                            x: 9
                            anchors.verticalCenter: parent.verticalCenter
                            visible: cell.modelData.g !== "droplet"
                            name: cell.modelData.g
                            size: 18
                            strokeWidth: 2.2
                            color: cell.modelData.tint
                        }
                        WeatherGlyph { // humidity: 岛仔's filled drop
                            visible: cell.modelData.g === "droplet"
                            x: cellGlyph.x
                            anchors.verticalCenter: parent.verticalCenter
                            name: "droplet"
                            size: 18
                        }
                        Column {
                            x: cellGlyph.x + cellGlyph.width + 7
                            width: parent.width - x - (cell.modelData.sun ? 13 : 6)
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1
                            Text {
                                width: parent.width
                                text: cell.modelData.label
                                color: "#c7c7cc"
                                font.pixelSize: root.captionSize
                                font.features: { "tnum": 1 }
                                elide: Text.ElideRight
                            }
                            Text {
                                width: parent.width
                                text: cell.modelData.v
                                color: "#ffffff"
                                font.pixelSize: cell.modelData.sun ? 13 : 15
                                font.weight: Font.Bold
                                font.features: { "tnum": 1 }
                                elide: Text.ElideRight
                            }
                        }
                        Icon {
                            visible: !!cell.modelData.sun
                            x: parent.width - 14
                            anchors.verticalCenter: parent.verticalCenter
                            name: "chevron-right"; size: 13; strokeWidth: 2.4
                            color: root.sunInk
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: !!cell.modelData.sun
                            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: root.view = "solar"
                        }
                    }
                }
            }
        }
    }

    // ---- days: seven columns, today lifted, the highs and lows as two lines with a wash between them ----
    Loader { // only the view shown is made
        active: root.view === "days"
        anchors.fill: parent
        sourceComponent: Item {
            id: daysView
            objectName: "weatherDays"
            readonly property real col: width / Math.max(1, root.days.length)
            readonly property real lo: Math.min.apply(null, root.days.map(d => d.min))
            readonly property real hi: Math.max.apply(null, root.days.map(d => d.max))
            readonly property real bandTop: 71
            readonly property real bandH: 12
            function yOf(t) { return bandTop + bandH - (t - lo) / Math.max(1, hi - lo) * bandH }
            function xOf(i) { return col * (i + 0.5) }

            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.next() }
            Rectangle {
                visible: root.days.length > 0
                x: 3; width: daysView.col - 6
                height: parent.height
                radius: 12
                color: root.tile
            }
            Repeater {
                model: root.days
                Item {
                    required property var modelData
                    required property int index
                    x: daysView.col * index
                    width: daysView.col
                    height: daysView.height
                    Text {
                        y: 0; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.dayName(index, modelData.date)
                        color: "#ffffff"
                        font.pixelSize: root.bodySize
                        font.weight: index === 0 ? Font.Bold : Font.Normal
                        elide: Text.ElideRight
                    }
                    Text {
                        y: 17; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.dateText(modelData.date)
                        color: root.grey
                        font.pixelSize: 11
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    WeatherGlyph { y: 32; anchors.horizontalCenter: parent.horizontalCenter; name: modelData.icon || "cloud"; size: 16 }
                    Text {
                        y: 48; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.deg(modelData.max)
                        color: "#ffffff"
                        font.pixelSize: 13
                        font.weight: Font.Bold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Text {
                        y: 93; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.deg(modelData.min)
                        color: "#c7c7cc"
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                }
            }
            Shape {
                visible: root.days.length > 1
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath { // the wash between the two lines
                    strokeColor: "transparent"
                    fillColor: Qt.rgba(0.96, 0.71, 0.25, 0.16)
                    PathPolyline {
                        path: root.days.map((d, i) => Qt.point(daysView.xOf(i), daysView.yOf(d.max)))
                            .concat(root.days.map((d, i) => Qt.point(daysView.xOf(i), daysView.yOf(d.min) + 6)).reverse())
                    }
                }
                ShapePath {
                    strokeColor: root.warm; strokeWidth: 2; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: root.days.map((d, i) => Qt.point(daysView.xOf(i), daysView.yOf(d.max))) }
                }
                ShapePath {
                    strokeColor: root.cool; strokeWidth: 2; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: root.days.map((d, i) => Qt.point(daysView.xOf(i), daysView.yOf(d.min) + 6)) }
                }
            }
            Repeater { // the dots on the two lines
                model: root.days.length > 1 ? root.days : []
                Item {
                    required property var modelData
                    required property int index
                    Rectangle { x: daysView.xOf(index) - 3.5; y: daysView.yOf(modelData.max) - 3.5; width: 7; height: 7; radius: 3.5; color: root.warm }
                    Rectangle { x: daysView.xOf(index) - 3.5; y: daysView.yOf(modelData.min) + 6 - 3.5; width: 7; height: 7; radius: 3.5; color: root.cool }
                }
            }
        }
    }

    // ---- hours: the next ten hours, the temperature on its line ----
    Loader { // only the view shown is made
        active: root.view === "hours"
        anchors.fill: parent
        sourceComponent: Item {
            id: hoursView
            objectName: "weatherHours"
            readonly property var temps: root.hours.filter(h => h.temp !== undefined).map(h => h.temp)
            readonly property real col: width / root.hourCount
            readonly property real lo: temps.length ? Math.min.apply(null, temps) : 0
            readonly property real hi: temps.length ? Math.max.apply(null, temps) : 0
            readonly property real bandTop: 60
            readonly property real bandH: 16
            function yOf(t) { return bandTop + bandH - (t - lo) / Math.max(1, hi - lo) * bandH }
            function xOf(i) { return col * (i + 0.5) }

            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.next() }
            Rectangle {
                visible: root.hours.length > 0
                x: 2; width: hoursView.col - 4
                height: parent.height
                radius: 12
                color: root.tile
            }
            Repeater {
                model: root.hours
                Item {
                    required property var modelData
                    required property int index
                    x: hoursView.col * index
                    width: hoursView.col
                    height: hoursView.height
                    Text {
                        y: 2; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.hourName(index, modelData.at)
                        color: index === 0 ? "#ffffff" : "#c7c7cc"
                        font.pixelSize: 11
                        font.weight: index === 0 ? Font.Bold : Font.Normal
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    WeatherGlyph { y: 19; anchors.horizontalCenter: parent.horizontalCenter; name: modelData.icon || "cloud"; size: 17 }
                    Text {
                        y: modelData.temp !== undefined ? hoursView.yOf(modelData.temp) - 19 : hoursView.bandTop
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.deg(modelData.temp)
                        color: "#ffffff"
                        font.pixelSize: 12
                        font.weight: Font.Bold
                        font.features: { "tnum": 1 }
                        clip: true
                    }
                    Text {
                        y: 92; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.rain !== undefined ? modelData.rain + "%" : ""
                        color: modelData.rain >= 50 ? root.cool : root.grey
                        font.pixelSize: 11
                        font.weight: modelData.rain >= 50 ? Font.Bold : Font.Normal
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                }
            }
            Shape {
                visible: hoursView.temps.length > 1
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: root.warm; strokeWidth: 2; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline {
                        path: root.hours.map((h, i) => h.temp === undefined ? null : Qt.point(hoursView.xOf(i), hoursView.yOf(h.temp)))
                                        .filter(p => p !== null)
                    }
                }
            }
            Repeater {
                model: hoursView.temps.length > 1 ? root.hours : []
                Rectangle {
                    required property var modelData
                    required property int index
                    visible: modelData.temp !== undefined
                    x: hoursView.xOf(index) - width / 2
                    y: hoursView.yOf(modelData.temp || 0) - height / 2
                    width: index === 0 ? 8 : 6; height: width; radius: width / 2
                    color: index === 0 ? "#ffffff" : root.warm
                }
            }
        }
    }

    Loader {
        active: root.view === "solar"
        anchors.fill: parent
        sourceComponent: WeatherSolar { page: root; onBack: root.view = "now" }
    }
}
