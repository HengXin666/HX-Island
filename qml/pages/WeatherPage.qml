// WeatherPage: Open-Meteo's weather where the user is (weather provider, card.detail), laid out as 岛仔's weather
// page: the glyph, the temperature as the page's one big figure, what it is like with today's high and low, and the
// place; feels like, humidity, wind and sunrise / sunset as a 2x2 block on the right; then the next seven days (today
// lifted, day and date, glyph, the chance of rain from 20 %, high over low with the two temperature lines between
// them) or, after a tap, the next ten hours (glyph, temperature line, chance of rain). The foot says when it was
// read and where from; a failed read, or one over an hour old, says so in the warning colour.
//   WeatherPage { card: activity }
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import HxUi

ColumnLayout {
    id: root
    objectName: "weatherPage"
    property var card
    readonly property var detail: card.detail || ({})
    readonly property var now: detail.now || ({})
    readonly property var days: (detail.days || []).slice(0, 7)
    readonly property var today: days.length ? days[0] : ({})
    // the hours from the one under way on, ten of them (a cached reply's older hours are dropped): ten columns keep
    // "100%" and "-40°" apart at the page's width
    readonly property int hourCount: 10
    readonly property var hours: {
        const t = Date.now() - 3600 * 1000
        return (detail.hours || []).filter(h => h.at > t).slice(0, hourCount)
    }
    // "hours" in a fixture opens the page on the hourly row; otherwise a tap on the row below switches it
    property bool hourly: detail.view === "hours"
    // the island has no clock running while open; "over an hour old" is judged when the page is made
    readonly property bool stale: !!detail.failed || (card.updatedAt > 0 && Date.now() - card.updatedAt > 3600 * 1000)
    readonly property string readAt: card.updatedAt > 0 ? Qt.formatTime(new Date(card.updatedAt), "hh:mm") : ""
    readonly property string weekdays: "日一二三四五六"
    readonly property color dim: Qt.rgba(1, 1, 1, 0.55)
    readonly property color faint: Qt.rgba(1, 1, 1, 0.4)
    readonly property color warm: Theme.warning // the highs, sunrise and sunset
    readonly property color cool: Theme.info    // the lows, rain
    spacing: Theme.space3
    // page contract (ROUTE.md): title two-colour, header buttons handed to the top bar
    readonly property real pageWidth: 419
    readonly property real pageHeight: dzWEATHER_H
    readonly property string pageTitle: "当地"
    readonly property string pageTitleAccent: "天气"
    readonly property color pageTitleAccentColor: "#66dbff" // daozai src/theme.rs:20 CYAN
    readonly property var headerActions: [{ "text": "刷新", "action": "weather.refresh" }, { "icon": "settings", "action": "weather.settings" }]
    readonly property real dzWEATHER_H: 232   // daozai src/app.rs:55
    // 岛仔's no-data state (daozai src/weather_ui.rs:1001-1011): no city configured means no snapshot, and no
    // network call is made from here
    readonly property bool empty: !detail.place && days.length === 0 && (now.temp === undefined || now.temp === null)

    function deg(v) { return v === undefined || v === null || isNaN(v) ? "–" : Math.round(v) + "°" }
    function clock(ms) { return ms > 0 ? Qt.formatTime(new Date(ms), "hh:mm") : "–" }
    function dayName(i, ms) { return i === 0 ? "今天" : i === 1 ? "明天" : "周" + weekdays[new Date(ms).getDay()] }
    function dateText(ms) { const d = new Date(ms); return (d.getMonth() + 1) + "/" + String(d.getDate()).padStart(2, "0") }
    function hourName(i, ms) { return i === 0 ? "现在" : new Date(ms).getHours() + "时" }

    Item { // daozai src/weather_ui.rs:1009-1010: title 13 Semibold WHITE at (209.5,104), hint 10.5 GRAY at (209.5,124)
        visible: root.empty
        Layout.fillWidth: true
        implicitHeight: 160
        Text { x: 209.5 - 36 - width / 2; y: 104 - 36 - 13; text: root.detail.failed ? "天气暂时取不到" : "还没有天气数据"
            color: "#ffffff"; font.pixelSize: 13; font.weight: Font.DemiBold }
        Text { x: 209.5 - 36 - width / 2; y: 124 - 36 - 10.5; text: "选择定位方式并应用位置后，这里会显示当前天气。"
            color: "#b2b2ba"; font.pixelSize: 11 } // GRAY
    }

    RowLayout { // now: the big figure on the left, the four details as a 2x2 block on the right
        visible: !root.empty
        Layout.fillWidth: true
        spacing: Theme.space3

        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            spacing: Theme.space3
            Icon {
                Layout.alignment: Qt.AlignVCenter
                name: root.now.icon || root.card.icon || "cloud"
                size: 40
                strokeWidth: 1.6
                color: "#ffffff"
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2
                Text {
                    objectName: "weatherTemp"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.card.value || root.deg(root.now.temp)
                    color: "#ffffff"
                    font.pixelSize: Theme.fontDisplay
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
                Item { // what it is like, then today's high / low while there is room for it
                    id: line
                    Layout.fillWidth: true
                    implicitHeight: desc.implicitHeight
                    Text {
                        id: desc
                        width: Math.min(implicitWidth, line.width)
                        text: root.now.text || ""
                        color: "#ffffff"
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Text {
                        x: desc.width + Theme.space2
                        width: line.width - x
                        anchors.baseline: desc.baseline
                        visible: root.days.length > 0 && width >= implicitWidth
                        text: root.deg(root.today.max) + " / " + root.deg(root.today.min)
                        color: root.dim
                        font.pixelSize: Theme.fontCaption
                        font.features: { "tnum": 1 }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Icon { name: "map-pin"; size: 12; color: root.dim }
                    Text {
                        objectName: "weatherPlace"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: root.detail.place || root.card.title || "天气"
                        color: root.dim
                        font.pixelSize: Theme.fontCaption
                        elide: Text.ElideRight
                    }
                }
            }
        }

        GridLayout {
            Layout.alignment: Qt.AlignVCenter
            columns: 2
            rowSpacing: Theme.space2
            columnSpacing: Theme.space2
            Repeater {
                model: [
                    { g: "thermometer", tint: root.warm, label: "体感", v: root.deg(root.now.feels) },
                    { g: "droplets", tint: root.cool, label: "湿度", v: root.now.humidity !== undefined ? root.now.humidity + "%" : "–" },
                    { g: "wind", tint: "#ffffff", label: root.now.windText || "风速", v: root.now.wind !== undefined ? root.now.wind + " km/h" : "–" },
                    { g: "sunrise", tint: root.warm, label: "日出 " + root.clock(root.detail.sunrise), v: "日落 " + root.clock(root.detail.sunset), sun: true }
                ]
                Rectangle {
                    required property var modelData
                    implicitWidth: 102
                    implicitHeight: 40
                    radius: Theme.radiusMd
                    // the sun tile in 岛仔's warm wash, the rest on the island's block colour
                    color: modelData.sun ? Theme.warningSoft : "#161618"
                    Icon {
                        id: tileGlyph
                        x: Theme.space2
                        anchors.verticalCenter: parent.verticalCenter
                        name: modelData.g
                        size: 14
                        color: modelData.tint
                    }
                    Column {
                        x: tileGlyph.x + tileGlyph.width + 6
                        width: parent.width - x - 6
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 1
                        Text {
                            width: parent.width
                            text: modelData.label
                            color: root.dim
                            font.pixelSize: Theme.fontCaption
                            font.features: { "tnum": 1 }
                            elide: Text.ElideRight
                        }
                        Text {
                            width: parent.width
                            text: modelData.v
                            color: "#ffffff"
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                            font.features: { "tnum": 1 }
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }

    Rectangle { Layout.fillWidth: true; implicitHeight: 1; visible: !root.empty; color: Qt.rgba(1, 1, 1, 0.08) }

    Item { // the days ahead, or the next hours: one tap switches
        visible: !root.empty
        id: ahead
        objectName: "weatherAhead"
        Layout.fillWidth: true
        implicitHeight: root.hourly ? hoursView.implicitHeight : daysView.implicitHeight

        MouseArea {
            anchors.fill: parent
            enabled: root.hours.length > 0
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: root.hourly = !root.hourly
        }

        Item { // seven equal columns, today on a lifted block; the highs and lows as two lines across the week
            id: daysView
            visible: !root.hourly
            width: parent.width
            implicitHeight: 122
            readonly property real col: width / Math.max(1, root.days.length)
            readonly property real lo: Math.min.apply(null, root.days.map(d => d.min))
            readonly property real hi: Math.max.apply(null, root.days.map(d => d.max))
            // the band the lines move in, between the highs' figures and the lows' figures
            readonly property real bandTop: 84
            readonly property real bandH: 14
            function yOf(t) { return bandTop + bandH - (t - lo) / Math.max(1, hi - lo) * bandH }
            function xOf(i) { return col * (i + 0.5) }

            Rectangle {
                visible: root.days.length > 0
                x: 2; width: daysView.col - 4
                height: parent.height
                radius: Theme.radiusMd
                color: "#161618"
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
                        y: 6; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.dayName(index, modelData.date)
                        color: index === 0 ? "#ffffff" : root.dim
                        font.pixelSize: Theme.fontCaption
                        font.weight: index === 0 ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                    }
                    Text {
                        y: 21; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.dateText(modelData.date)
                        color: root.faint
                        font.pixelSize: 10
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Icon { y: 35; anchors.horizontalCenter: parent.horizontalCenter; name: modelData.icon || "cloud"; size: 16; color: "#ffffff" }
                    Text { // a chance of rain under 20 % is noise
                        y: 52; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.rain >= 20 ? modelData.rain + "%" : ""
                        color: root.cool
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                    }
                    Text {
                        y: 66; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.deg(modelData.max)
                        color: "#ffffff"
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Text {
                        y: 103; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.deg(modelData.min)
                        color: root.dim
                        font.pixelSize: Theme.fontCaption
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                }
            }
            Shape {
                visible: root.days.length > 1
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: root.warm; strokeWidth: 1.5; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: root.days.map((d, i) => Qt.point(daysView.xOf(i), daysView.yOf(d.max))) }
                }
                ShapePath {
                    strokeColor: root.cool; strokeWidth: 1.5; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: root.days.map((d, i) => Qt.point(daysView.xOf(i), daysView.yOf(d.min) + 4)) }
                }
            }
            Repeater { // the dots on the two lines
                model: root.days.length > 1 ? root.days : []
                Item {
                    required property var modelData
                    required property int index
                    Rectangle { x: daysView.xOf(index) - 2.5; y: daysView.yOf(modelData.max) - 2.5; width: 5; height: 5; radius: 2.5; color: root.warm }
                    Rectangle { x: daysView.xOf(index) - 2.5; y: daysView.yOf(modelData.min) + 4 - 2.5; width: 5; height: 5; radius: 2.5; color: root.cool }
                }
            }
        }

        Item { // the next ten hours: hour, glyph, the temperature on its line, the chance of rain
            id: hoursView
            visible: root.hourly
            width: parent.width
            implicitHeight: 118
            readonly property var temps: root.hours.filter(h => h.temp !== undefined).map(h => h.temp)
            readonly property real col: width / root.hourCount
            readonly property real lo: temps.length ? Math.min.apply(null, temps) : 0
            readonly property real hi: temps.length ? Math.max.apply(null, temps) : 0
            readonly property real bandTop: 66
            readonly property real bandH: 16
            function yOf(t) { return bandTop + bandH - (t - lo) / Math.max(1, hi - lo) * bandH }
            function xOf(i) { return col * (i + 0.5) }

            Repeater {
                model: root.hours
                Item {
                    required property var modelData
                    required property int index
                    x: hoursView.col * index
                    width: hoursView.col
                    height: hoursView.height
                    Text {
                        y: 6; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.hourName(index, modelData.at)
                        color: index === 0 ? "#ffffff" : root.dim
                        font.pixelSize: 10
                        font.weight: index === 0 ? Font.DemiBold : Font.Normal
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Icon { y: 24; anchors.horizontalCenter: parent.horizontalCenter; name: modelData.icon || "cloud"; size: 15; color: "#ffffff" }
                    Text {
                        y: modelData.temp !== undefined ? hoursView.yOf(modelData.temp) - 17 : hoursView.bandTop
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.deg(modelData.temp)
                        color: "#ffffff"
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideNone
                        clip: true
                    }
                    Text {
                        y: 98; width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.rain + "%"
                        color: modelData.rain >= 50 ? root.cool : root.faint
                        font.pixelSize: 10
                        font.weight: modelData.rain >= 50 ? Font.DemiBold : Font.Normal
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
                    strokeColor: root.warm; strokeWidth: 1.5; fillColor: "transparent"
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
                    width: index === 0 ? 6 : 4; height: width; radius: width / 2
                    color: index === 0 ? "#ffffff" : root.warm
                }
            }
        }
    }

    RowLayout { // the foot: what the row shows and how to switch, when it was read and where from
        visible: !root.empty
        Layout.fillWidth: true
        spacing: Theme.space2
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.stale ? (root.detail.failed ? "没读到新的, 下次展开再试" : "超过一小时没更新")
                 : root.hours.length ? (root.hourly ? "未来 " + root.hours.length + " 小时 · 点一下看七日" : "未来七日 · 点一下看逐小时") : "未来七日"
            color: root.stale ? Theme.warning : root.faint
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideRight
        }
        Text {
            Layout.maximumWidth: root.width * 0.45
            text: (root.readAt ? root.readAt + " · " : "") + "Open-Meteo"
            color: root.stale ? Theme.warning : root.faint
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
            elide: Text.ElideLeft
        }
    }
}
