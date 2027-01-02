// WeatherPage: 岛仔's 天气 page 1:1 (daozai src/weather_ui.rs:956-1358, paint_forecast :564, paint_sun_times :416),
// drawn in the island's 419×232 page coordinates. Data is HX-Island's weather card (weather provider, card.detail):
// now {temp, feels, humidity, wind, text, icon}, days [{date, max, min, icon, rain}], hours [{at, temp, icon, rain}],
// place, sunrise / sunset (ms), failed; card.updatedAt. No network call is made from here.
// Views: forecast (current block + 2×2 tiles + 7-day row with the high/low band), hourly (「看逐小时 ›」), and the
// sunrise/sunset view opened from the 日出/日落 tile (「返回天气」 goes back).
//   WeatherPage { card: activity }
import QtQuick
import QtQuick.Shapes
import HxUi
import "dzweather.js" as DzWeather

Item {
    id: root
    objectName: "weatherPage"
    property var card
    readonly property var detail: (card && card.detail) || ({})
    readonly property var now: detail.now || ({})
    readonly property var days: (detail.days || []).slice(0, dzFORECAST_DAYS)
    readonly property var today: days.length ? days[0] : ({})
    readonly property int hourCount: 12
    readonly property var hours: {
        const t = Date.now() - 3600 * 1000
        return (detail.hours || []).filter(h => h.at > t).slice(0, hourCount)
    }
    property bool hourly: detail.view === "hours"
    property bool solar: detail.view === "solar"
    readonly property bool stale: !!detail.failed || (card && card.updatedAt > 0 && Date.now() - card.updatedAt > 3600 * 1000)
    readonly property string readAt: card && card.updatedAt > 0 ? Qt.formatTime(new Date(card.updatedAt), "hh:mm") : ""
    readonly property string weekdays: "日一二三四五六"

    // page contract (ROUTE.md)
    readonly property real pageWidth: 419
    readonly property real pageHeight: dzWEATHER_H
    readonly property string pageTitle: solar && !empty ? "日出" : "当地"   // solar view title per ref weather-sunrise-sunset
    readonly property string pageTitleAccent: solar && !empty ? "日落" : "天气"
    readonly property color pageTitleAccentColor: solar && !empty ? dzSUN : dzCYAN
    readonly property var headerActions: [{ "text": "刷新", "action": "weather.refresh" }, { "icon": "settings", "action": "weather.settings" }]
    width: pageWidth
    height: pageHeight

    // 岛仔 constants
    readonly property real dzWEATHER_H: 232            // daozai src/app.rs:55
    readonly property int dzFORECAST_DAYS: 7            // daozai src/weather.rs FORECAST_DAYS
    readonly property real dzPLACE_MAX: 84              // daozai src/weather_ui.rs:126
    readonly property color dzWHITE: "#ffffff"          // daozai src/theme.rs:26
    readonly property color dzGRAY: "#b2b2ba"           // daozai src/theme.rs:27
    readonly property color dzDIM: "#8e8e99"            // daozai src/theme.rs:28
    readonly property color dzCYAN: "#66dbff"           // daozai src/theme.rs:20
    readonly property color dzSUN: "#ffc448"            // daozai src/weather_ui.rs:11
    readonly property color dzSUN_LIGHT: "#ffe078"      // daozai src/weather_ui.rs:13
    readonly property color dzRAIN: "#60aaff"           // daozai src/weather_ui.rs:21
    readonly property color dzWARN: "#ffa64d"           // daozai src/weather_ui.rs:25
    readonly property color dzTILE: Qt.rgba(1, 1, 1, 9 / 255)   // daozai src/weather_ui.rs:377 white_alpha(9)
    readonly property color dzRULE: Qt.rgba(1, 1, 1, 16 / 255)  // daozai src/weather_ui.rs:593 white_alpha(16)
    readonly property real dzFOOTER: dzWEATHER_H - 4    // daozai src/weather_ui.rs:1003
    readonly property real dzSPAN: 371 / dzFORECAST_DAYS // daozai src/weather_ui.rs:596

    readonly property bool empty: !detail.place && days.length === 0 && (now.temp === undefined || now.temp === null)

    function deg(v) { return v === undefined || v === null || isNaN(v) ? "—" : Math.round(v) + "°" }
    function clock(ms) { return ms > 0 ? Qt.formatTime(new Date(ms), "hh:mm") : "--:--" }
    function dayName(i, ms) { return i === 0 ? "今天" : i === 1 ? "明天" : "周" + weekdays[new Date(ms).getDay()] }
    function dateText(ms) { if (!ms) return "--/--"; const d = new Date(ms); return String(d.getMonth() + 1).padStart(2, "0") + "/" + String(d.getDate()).padStart(2, "0") }
    function col(i) { return 24 + dzSPAN * (i + 0.5) }   // daozai src/weather_ui.rs:597
    // 岛仔's icon kind (weather.rs kind(code, day)) from a now / day / hour entry; an entry without a code (an old
    // cache, a fixture) falls back to its glyph name. Days are drawn as day (weather_ui.rs:608 kind(day.code, true)).
    function kindOf(o, day) {
        if (!o) return "cloud"
        if (o.code !== undefined && o.code !== null)
            return DzWeather.kind(o.code, day !== undefined ? day : o.day !== undefined ? !!o.day : !/moon/.test(o.icon || ""))
        return DzWeather.kindOfGlyph(o.icon || (card && card.icon) || "cloud")
    }
    readonly property string nowKind: kindOf(now)
    readonly property var nowTint: DzWeather.tint(nowKind)

    // ambient_clock (weather_ui.rs:643, AMBIENT_SECS :78): the big icon moves for 6 s after the page shows, then
    // holds still (no repaints) until the pointer is over the page again; it resumes where it stopped
    property real ambient: 0
    property real ambientLeft: 6
    onVisibleChanged: if (visible) ambientLeft = 6
    HoverHandler { id: pageHover }
    Timer {
        interval: 33; repeat: true
        running: root.visible && !root.empty && !root.solar && (root.ambientLeft > 0 || pageHover.hovered)
        property real last: 0
        onRunningChanged: last = Date.now()
        onTriggered: {
            const now = Date.now(), dt = Math.min(0.1, Math.max(0, (now - last) / 1000))
            last = now
            root.ambient += dt
            root.ambientLeft = Math.max(0, root.ambientLeft - dt)
        }
    }

    // egui c.text(x, baseline, …, size, weight, color, align)
    component T: Text {
        property real bx
        property real by
        property int al: Text.AlignLeft
        property real maxW: 0
        x: al === Text.AlignLeft ? bx : al === Text.AlignRight ? bx - width : bx - width / 2
        y: by - baselineOffset
        width: maxW > 0 ? Math.min(implicitWidth, maxW) : implicitWidth
        elide: maxW > 0 ? Text.ElideRight : Text.ElideNone
        color: root.dzWHITE
        font.features: { "tnum": 1 }
    }

    // ---------- no data (daozai src/weather_ui.rs:1001-1011) ----------
    Item {
        visible: root.empty
        anchors.fill: parent
        T { bx: 209.5; by: root.detail.unset ? 92 : 104; al: Text.AlignHCenter
            text: root.detail.unset ? "还没有设置城市" : root.detail.failed ? "天气暂时取不到" : "还没有天气数据"
            font.pixelSize: 13; font.weight: Font.DemiBold }
        T { bx: 209.5; by: root.detail.unset ? 112 : 124; al: Text.AlignHCenter; maxW: 320
            text: root.detail.unset ? "在设置里添加城市后，这里显示当地天气（不会按 IP 定位）" : "选择定位方式并应用位置后，这里会显示当前天气。"
            color: root.dzGRAY; font.pixelSize: Math.round(10.5) }
        Rectangle { // #171: 去设置城市 → 设置 › 天气, the city field focused
            objectName: "weatherSetCity"
            visible: !!root.detail.unset
            anchors.horizontalCenter: parent.horizontalCenter
            y: 132; width: setT.implicitWidth + 28; height: 26; radius: 13
            color: setHover.hovered ? "#38383c" : "#28282b" // daozai src/theme.rs:29-30 BTN / BTN_HOVER
            Row {
                anchors.centerIn: parent; spacing: 5
                Icon { name: "map-pin"; size: 13; color: root.dzCYAN; anchors.verticalCenter: parent.verticalCenter }
                Text { id: setT; text: "去设置城市"; color: root.dzWHITE; font.pixelSize: 12; font.weight: Font.DemiBold
                       anchors.verticalCenter: parent.verticalCenter }
            }
            HoverHandler { id: setHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.openCitySettings() }
        }
    }
    // the page is handed only its card; the hub that opens settings is the expanded view's (a parent's `hub`)
    property QtObject hub: null
    function openCitySettings() {
        let h = root.hub, p = root.parent
        while (!h && p) { if (p.hub) h = p.hub; p = p.parent }
        if (h) h.activate((root.card && root.card.id) || "weather/now", "settings:weather")
    }

    // ---------- forecast view (paint_forecast, daozai src/weather_ui.rs:564-632) ----------
    Item {
        id: forecast
        visible: !root.empty && !root.solar
        anchors.fill: parent

        // glow in the kind's tint α.16 r 56 (c.glow, paint.rs:235) + the animated icon (66,72) size 46 (weather_ui.rs:566-568)
        Canvas {
            x: 66 - 56; y: 72 - 56; width: 112; height: 112
            readonly property var tintRgb: root.nowTint
            onTintRgbChanged: requestPaint()
            onPaint: { const g = getContext("2d"); g.reset(); DzWeather.glow(g, 56, 56, 56, tintRgb, 0.16) }
        }
        WeatherIcon { objectName: "weatherNowIcon"; x: 66 - 23; y: 72 - 23; size: 46; kind: root.nowKind; t: root.ambient }
        T { objectName: "weatherTemp"; bx: 99; by: 82; text: root.deg(root.now.temp); font.pixelSize: 34; font.weight: Font.Bold }
        T { id: desc; bx: 99; by: 100; maxW: 104; text: root.now.text || ""; font.pixelSize: 12; font.weight: Font.DemiBold }
        T { bx: 99 + desc.width + 6; by: 100; font.pixelSize: Math.round(10.5); color: root.dzGRAY
            text: root.deg(root.today.max) + " / " + root.deg(root.today.min)
            visible: root.days.length > 0 && desc.width + 6 + implicitWidth <= 106 }
        // location glyph (103,112) + place 10 GRAY at (110,116), max 84
        Rectangle { x: 103 - 3.4; y: 112 - 1.6 - 3.4; width: 6.8; height: 6.8; radius: 3.4; color: root.dzDIM
            Rectangle { anchors.centerIn: parent; width: 2.6; height: 2.6; radius: 1.3; color: "black" } }
        Shape { ShapePath { fillColor: root.dzDIM; strokeColor: "transparent"
            startX: 103 - 2.9; startY: 112 - 0.2; PathLine { x: 103 + 2.9; y: 112 - 0.2 } PathLine { x: 103; y: 112 + 4.2 } } }
        T { objectName: "weatherPlace"; bx: 110; by: 116; maxW: root.dzPLACE_MAX; font.pixelSize: 10; color: root.dzGRAY
            text: root.detail.place || (root.card && root.card.title) || "天气" }

        // stat tiles: x 212 / 300, w 84, y 38 / 77, h 34, r 9 (stat_tile :376)
        Repeater {
            model: [
                { x: 212, y: 38, g: "thermometer", tint: root.dzWARN, label: "体感", v: root.deg(root.now.feels) },
                { x: 300, y: 38, g: "droplets", tint: root.dzRAIN, label: "湿度", v: root.now.humidity !== undefined ? root.now.humidity + "%" : "—" },
                { x: 212, y: 77, g: "wind", tint: root.dzCYAN, label: "风速", v: root.now.wind !== undefined ? Math.round(root.now.wind) + " km/h" : "—" }
            ]
            Item {
                required property var modelData
                Rectangle { x: modelData.x; y: modelData.y; width: 84; height: 34; radius: 9; color: root.dzTILE }
                Icon { x: modelData.x + 14 - 6.5; y: modelData.y + 17 - 6.5; name: modelData.g; size: 13; color: modelData.tint }
                T { bx: modelData.x + 27; by: modelData.y + 14; text: modelData.label; font.pixelSize: 9; color: root.dzGRAY }
                T { bx: modelData.x + 27; by: modelData.y + 28.5; maxW: 84 - 31; text: modelData.v; font.pixelSize: Math.round(11.5); font.weight: Font.DemiBold }
            }
        }
        // 4th tile = sunrise entry (warm fill SUN α0.13, chevron), opens the solar view
        Item {
            id: entry
            Rectangle { x: 300; y: 77; width: 84; height: 34; radius: 9; color: Qt.rgba(1, 0.77, 0.28, entryMa.containsMouse ? 0.20 : 0.13) }
            Icon { x: 314 - 6.5; y: 93 - 6.5; name: "sunrise"; size: 13; color: root.dzSUN }
            T { bx: 327; by: 91.5; text: "日出 " + root.clock(root.detail.sunrise); font.pixelSize: Math.round(9.5); color: root.dzGRAY }
            T { bx: 327; by: 105; text: "日落 " + root.clock(root.detail.sunset); font.pixelSize: Math.round(9.5); font.weight: Font.DemiBold }
            Shape { ShapePath { strokeColor: Qt.rgba(1, 0.77, 0.28, 0.9); strokeWidth: 1.3; fillColor: "transparent"
                capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                startX: 375; startY: 90; PathLine { x: 378; y: 94 } PathLine { x: 375; y: 98 } } }
            MouseArea { id: entryMa; x: 300; y: 77; width: 84; height: 34; hoverEnabled: true
                cursorShape: Qt.PointingHandCursor; onClicked: root.solar = true }
        }

        Rectangle { x: 24; y: 122 - 0.4; width: 371; height: 0.8; color: root.dzRULE }

        // 7-day row
        Item {
            id: daysView
            objectName: "weatherAhead"
            visible: !root.hourly
            anchors.fill: parent
            readonly property real lo: root.days.length ? Math.min.apply(null, root.days.map(d => d.min)) : 0
            readonly property real hi: root.days.length ? Math.max.apply(null, root.days.map(d => d.max)) : 0
            function cy(t) { return 202 - (t - lo) / Math.max(1, hi - lo) * 12 }   // :599
            Rectangle { x: root.col(0) - 24; y: 125; width: 48; height: 94; radius: 9; color: root.dzTILE }
            Repeater {
                model: root.dzFORECAST_DAYS
                Item {
                    required property int index
                    readonly property var d: root.days[index]
                    readonly property real cx: root.col(index)
                    T { visible: !d; bx: cx; by: 172; al: Text.AlignHCenter; text: "—"; font.pixelSize: 12; color: root.dzDIM }
                    T { visible: !!d; bx: cx; by: 135; al: Text.AlignHCenter; text: d ? root.dayName(index, d.date) : ""
                        font.pixelSize: Math.round(9.5); font.weight: index === 0 ? Font.DemiBold : Font.Normal; color: index === 0 ? root.dzWHITE : root.dzGRAY }
                    T { visible: !!d; bx: cx; by: 145; al: Text.AlignHCenter; text: d ? root.dateText(d.date) : ""; font.pixelSize: Math.round(8.5); color: root.dzDIM }
                    WeatherIcon { visible: !!d; x: cx - 8; y: 156.5 - 8; size: 16; kind: root.kindOf(d, true) }   // :608
                    T { visible: !!d && d.rain >= 20; bx: cx; by: 173.5; al: Text.AlignHCenter; text: d ? d.rain + "%" : ""
                        font.pixelSize: Math.round(8.5); font.weight: Font.DemiBold; color: root.dzRAIN }
                    T { visible: !!d; bx: cx; by: 187; al: Text.AlignHCenter; text: d ? root.deg(d.max) : ""; font.pixelSize: 11; font.weight: Font.DemiBold }
                    T { visible: !!d; bx: cx; by: 216; al: Text.AlignHCenter; text: d ? root.deg(d.min) : ""; font.pixelSize: 10; color: root.dzGRAY }
                }
            }
            Shape {
                visible: root.days.length >= 2
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath { // band between the curves (SUN α.26 → RAIN α.22)
                    strokeColor: "transparent"
                    fillGradient: LinearGradient { x1: 0; y1: 188; x2: 0; y2: 204
                        GradientStop { position: 0; color: Qt.rgba(1, 0.77, 0.28, 0.26) }
                        GradientStop { position: 1; color: Qt.rgba(0.38, 0.67, 1, 0.22) } }
                    PathPolyline { path: root.days.map((d, i) => Qt.point(root.col(i), daysView.cy(d.max)))
                        .concat(root.days.slice().reverse().map((d, j) => Qt.point(root.col(root.days.length - 1 - j), daysView.cy(d.min)))) }
                }
                ShapePath { strokeColor: Qt.rgba(1, 0.77, 0.28, 0.95); strokeWidth: 1.5; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: root.days.map((d, i) => Qt.point(root.col(i), daysView.cy(d.max))) } }
                ShapePath { strokeColor: Qt.rgba(0.38, 0.67, 1, 0.95); strokeWidth: 1.5; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: root.days.map((d, i) => Qt.point(root.col(i), daysView.cy(d.min))) } }
            }
            Repeater {
                model: root.days.length >= 2 ? root.days : []
                Item {
                    required property var modelData
                    required property int index
                    readonly property real r: index === 0 ? 2.6 : 2.0
                    Rectangle { x: root.col(index) - r; y: daysView.cy(modelData.max) - r; width: 2 * r; height: width; radius: r; color: root.dzSUN }
                    Rectangle { x: root.col(index) - r; y: daysView.cy(modelData.min) - r; width: 2 * r; height: width; radius: r; color: root.dzRAIN }
                }
            }
        }

        // hourly row (nearest to weather_ui/hourly.rs: same band 125–219, 12 columns over 24…395)
        Item {
            id: hoursView
            visible: root.hourly
            anchors.fill: parent
            readonly property real span: 371 / root.hourCount
            readonly property var temps: root.hours.filter(h => h.temp !== undefined).map(h => h.temp)
            readonly property real lo: temps.length ? Math.min.apply(null, temps) : 0
            readonly property real hi: temps.length ? Math.max.apply(null, temps) : 0
            function hx(i) { return 24 + span * (i + 0.5) }
            function hy(t) { return 200 - (t - lo) / Math.max(1, hi - lo) * 14 }
            Repeater {
                model: root.hours
                Item {
                    required property var modelData
                    required property int index
                    T { bx: hoursView.hx(index); by: 135; al: Text.AlignHCenter; font.pixelSize: Math.round(9.5)
                        text: index === 0 ? "现在" : new Date(modelData.at).getHours() + "时"
                        font.weight: index === 0 ? Font.DemiBold : Font.Normal; color: index === 0 ? root.dzWHITE : root.dzGRAY }
                    // hourly.rs:96-106: icon 15; a night shower is the small storm cloud without the sun
                    WeatherIcon { x: hoursView.hx(index) - 7.5; y: 152 - 7.5; size: 15; kind: root.kindOf(modelData)
                        nightShower: kind === "shower" && modelData.day === false }
                    T { bx: hoursView.hx(index); by: 173.5; al: Text.AlignHCenter; visible: modelData.rain >= 20; text: modelData.rain + "%"
                        font.pixelSize: Math.round(8.5); font.weight: Font.DemiBold; color: root.dzRAIN }
                    T { bx: hoursView.hx(index); by: modelData.temp !== undefined ? hoursView.hy(modelData.temp) - 6 : 190; al: Text.AlignHCenter
                        text: root.deg(modelData.temp); font.pixelSize: 10; font.weight: Font.DemiBold }
                }
            }
            Shape {
                visible: hoursView.temps.length > 1
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath { strokeColor: Qt.rgba(1, 0.77, 0.28, 0.95); strokeWidth: 1.5; fillColor: "transparent"
                    PathPolyline { path: root.hours.filter(h => h.temp !== undefined).map((h) => Qt.point(hoursView.hx(root.hours.indexOf(h)), hoursView.hy(h.temp))) } }
            }
        }

        MouseArea { // forecast hit (24,122,371,94) toggles hourly (:80)
            x: 24; y: 122; width: 371; height: 94
            enabled: root.hours.length > 0
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: root.hourly = !root.hourly
        }
        // footer: 「看逐小时 ›」 8.5 GRAY (26,footer); stamp 8.5 DIM right at 394−source_w; source 10 GRAY right 404
        T { visible: root.hours.length > 0; bx: 26; by: root.dzFOOTER; text: root.hourly ? "看七日 ›" : "看逐小时 ›"; font.pixelSize: Math.round(8.5); color: root.dzGRAY }
    }

    // ---------- sunrise / sunset view (paint_sun_times, daozai src/weather_ui.rs:416-560) ----------
    Item {
        id: sun
        visible: !root.empty && root.solar
        anchors.fill: parent
        readonly property real nowMs: Date.now()
        readonly property real dayStart: { const d = new Date(nowMs); d.setHours(0, 0, 0, 0); return d.getTime() }
        readonly property real dayEnd: dayStart + 86400000
        readonly property real rise: root.detail.sunrise || 0
        readonly property real set: root.detail.sunset || 0
        readonly property bool known: rise > 0 && set > rise
        readonly property bool isToday: known && rise >= dayStart && rise < dayEnd
        readonly property real progress: isToday ? Math.max(0, Math.min(1, (nowMs - rise) / (set - rise))) : -1
        readonly property bool shown: isToday && nowMs >= rise && nowMs <= set
        readonly property int target: isToday && nowMs < set ? (nowMs < rise ? 0 : 2) : -1
        function px(p) { return 190 + p * 190 }
        function py(p) { return 128 - 60 * Math.sin(Math.PI * p) }
        function hm(min) { return String(Math.floor(min / 60)).padStart(2, "0") + ":" + String(min % 60).padStart(2, "0") }

        // back pill (34,37,76,19) r9.5 white α14
        Rectangle { x: 34; y: 37; width: 76; height: 19; radius: 9.5; color: Qt.rgba(1, 1, 1, 14 / 255) }
        Shape { ShapePath { strokeColor: root.dzGRAY; strokeWidth: 1.4; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            startX: 46; startY: 42.5; PathLine { x: 42.5; y: 46.5 } PathLine { x: 46; y: 50.5 } } }
        T { bx: 51; by: 50.5; text: "返回天气"; font.pixelSize: 10; color: root.dzGRAY }
        MouseArea { x: 34; y: 37; width: 76; height: 19; cursorShape: Qt.PointingHandCursor; onClicked: root.solar = false }
        T { id: sunPlace; bx: 384; by: 50.5; al: Text.AlignRight; maxW: 150; text: root.detail.place || ""; font.pixelSize: 10; color: root.dzGRAY }
        Rectangle { x: sunPlace.x - 7 - 3.4; y: 46 - 1.6 - 3.4; width: 6.8; height: 6.8; radius: 3.4; color: root.dzGRAY
            Rectangle { anchors.centerIn: parent; width: 2.6; height: 2.6; radius: 1.3; color: "black" } }
        Shape { ShapePath { fillColor: root.dzGRAY; strokeColor: "transparent"
            startX: sunPlace.x - 7 - 2.9; startY: 46 - 0.2; PathLine { x: sunPlace.x - 7 + 2.9; y: 46 - 0.2 } PathLine { x: sunPlace.x - 7; y: 46 + 4.2 } } }

        // left: countdown
        readonly property int minutes: target === 0 ? Math.ceil(Math.max(0, rise - nowMs) / 60000) : target === 2 ? Math.ceil(Math.max(0, set - nowMs) / 60000) : 0
        T { bx: 40; by: 78; font.pixelSize: Math.round(10.5); color: root.dzGRAY
            text: !sun.isToday ? "日出时间" : sun.target === 0 ? "距离日出" : sun.target === 2 ? "距离日落" : "今日已日落" }
        T { bx: 39; by: 111; font.pixelSize: 30; font.weight: Font.Bold
            text: !sun.isToday ? root.clock(sun.rise) : sun.target >= 0 ? sun.hm(sun.minutes) : root.clock(sun.set) }
        T { visible: sun.target >= 0; bx: 40; by: 124; text: "小时 : 分钟"; font.pixelSize: Math.round(9.5); color: root.dzDIM }
        T { visible: sun.isToday && sun.target < 0; bx: 40; by: 128; text: "白昼已经结束"; font.pixelSize: 10; color: root.dzDIM }
        T { visible: !sun.isToday; bx: 40; by: 132; text: "日照进度待更新"; font.pixelSize: Math.round(9.5); color: root.dzWARN }
        Item {
            visible: sun.target >= 0
            Rectangle { x: 36; y: 133; width: chip.implicitWidth + 16; height: 19; radius: 9.5; color: Qt.rgba(1, 0.77, 0.28, 0.16) }
            T { id: chip; bx: 44; by: 147; font.pixelSize: Math.round(10.5); font.weight: Font.DemiBold; color: root.dzSUN
                text: sun.target === 0 ? "日出 " + root.clock(sun.rise) : "日落 " + root.clock(sun.set) }
        }
        T { visible: sun.isToday && sun.progress >= 0; bx: 40; by: 168; font.pixelSize: Math.round(9.5); color: root.dzDIM
            text: "日照已过 " + Math.round(sun.progress * 100) + "%" }

        // right: sky arc x 190…380, horizon 128, height 60
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath { // sky under the arc
                strokeColor: "transparent"
                fillGradient: LinearGradient { x1: 0; y1: 68; x2: 0; y2: 128
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 4 / 255) } GradientStop { position: 1; color: "transparent" } }
                PathPolyline { path: Array.from({ length: 61 }, (_, i) => Qt.point(sun.px(i / 60), sun.py(i / 60))) }
            }
            ShapePath { // dashed track
                strokeColor: Qt.rgba(1, 1, 1, 70 / 255); strokeWidth: 1.2; fillColor: "transparent"
                strokeStyle: ShapePath.DashLine; dashPattern: [2.5, 2.5]
                PathPolyline { path: Array.from({ length: 61 }, (_, i) => Qt.point(sun.px(i / 60), sun.py(i / 60))) }
            }
            ShapePath { // lit part
                strokeColor: sun.shown && sun.progress > 0 ? root.dzSUN : "transparent"; strokeWidth: 2; fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathPolyline { path: Array.from({ length: 61 }, (_, i) => Math.max(0, sun.progress) * i / 60).map(p => Qt.point(sun.px(p), sun.py(p))) }
            }
        }
        Rectangle { x: 180; y: 128 - 0.4; width: 210; height: 0.8; color: Qt.rgba(1, 1, 1, 36 / 255) }
        Repeater {
            model: [{ p: 0, l: "日出", t: root.clock(sun.rise) },
                    { p: 0.5, l: "白昼中点", t: sun.known ? root.clock((sun.rise + sun.set) / 2) : "--:--" },
                    { p: 1, l: "日落", t: root.clock(sun.set) }]
            Item {
                required property var modelData
                required property int index
                readonly property bool next: sun.target === index
                Rectangle { visible: index !== 1; x: sun.px(modelData.p) - 2.6; y: sun.py(modelData.p) - 2.6; width: 5.2; height: 5.2; radius: 2.6
                    color: next ? root.dzSUN : root.dzGRAY }
                Rectangle { visible: index === 1; x: sun.px(0.5) - 0.5; y: sun.py(0.5) - 4; width: 1; height: 6; color: Qt.rgba(1, 1, 1, 60 / 255) }
                T { bx: sun.px(modelData.p); by: 144; al: Text.AlignHCenter; text: modelData.l; font.pixelSize: Math.round(9.5); color: next ? root.dzSUN : root.dzGRAY }
                T { bx: sun.px(modelData.p); by: 158; al: Text.AlignHCenter; text: modelData.t; font.pixelSize: 11; font.weight: Font.DemiBold }
            }
        }
        Item { // the sun on the arc
            visible: sun.shown
            readonly property real cx: sun.px(Math.max(0, sun.progress))
            readonly property real cy: sun.py(Math.max(0, sun.progress))
            Rectangle { x: parent.cx - 26; y: parent.cy - 26; width: 52; height: 52; radius: 26; color: Qt.rgba(1, 0.77, 0.28, 0.12) }
            Rectangle { x: parent.cx - 8; y: parent.cy - 8; width: 16; height: 16; radius: 8; color: root.dzSUN
                border.color: root.dzSUN_LIGHT; border.width: 1.5 }
        }

        // bottom: 24 h day/night bar (40,192,344,7)
        Item {
            visible: sun.known
            readonly property int dayMin: Math.max(0, Math.round((sun.set - sun.rise) / 60000))
            readonly property int nightMin: Math.max(0, 1440 - dayMin)
            function frac(at) { return Math.max(0, Math.min(1, (at - sun.dayStart) / 86400000)) }
            T { bx: 40; by: 186; font.pixelSize: 10; color: root.dzGRAY
                text: "白昼 " + Math.floor(parent.dayMin / 60) + "小时" + String(parent.dayMin % 60).padStart(2, "0") + "分" }
            T { bx: 384; by: 186; al: Text.AlignRight; font.pixelSize: 10; color: root.dzDIM
                text: "夜晚 " + Math.floor(parent.nightMin / 60) + "小时" + String(parent.nightMin % 60).padStart(2, "0") + "分" }
            Rectangle { x: 40; y: 192; width: 344; height: 7; radius: 3.5; color: "#26325c" }
            Rectangle {
                x: 40 + 344 * parent.frac(sun.rise); y: 192; height: 7
                width: Math.max(0, 344 * (parent.frac(sun.set) - parent.frac(sun.rise)))
                gradient: Gradient { orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#ff8c54" } GradientStop { position: 0.5; color: root.dzSUN_LIGHT } GradientStop { position: 1; color: "#ff805c" } }
            }
            T { bx: 40; by: 211; text: "0:00"; font.pixelSize: Math.round(8.5); color: root.dzDIM }
            T { bx: 384; by: 211; al: Text.AlignRight; text: "24:00"; font.pixelSize: Math.round(8.5); color: root.dzDIM }
            Item {
                visible: sun.isToday
                readonly property real nx: 40 + 344 * parent.frac(sun.nowMs)
                Rectangle { x: parent.nx - 5.2; y: 195.5 - 5.2; width: 10.4; height: 10.4; radius: 5.2; color: "black" }
                Rectangle { x: parent.nx - 3.6; y: 195.5 - 3.6; width: 7.2; height: 7.2; radius: 3.6; color: root.dzWHITE }
                T { bx: Math.max(84, Math.min(336, parent.nx)); by: 211; al: Text.AlignHCenter; font.pixelSize: Math.round(8.5); font.weight: Font.DemiBold
                    text: "现在 " + root.clock(sun.nowMs) }
            }
        }
    }

    // footer stamp + source (both views; daozai src/weather_ui.rs:1017-1025, weather_credit :972-990)
    T { id: source; visible: !root.empty; bx: 404; by: root.dzFOOTER; al: Text.AlignRight; text: "Open-Meteo"; font.pixelSize: 10; color: root.dzGRAY }
    T { visible: !root.empty && root.readAt !== ""; bx: 394 - source.width; by: root.dzFOOTER; al: Text.AlignRight; text: root.readAt
        font.pixelSize: Math.round(8.5); color: root.stale ? root.dzWARN : root.dzDIM }
}
