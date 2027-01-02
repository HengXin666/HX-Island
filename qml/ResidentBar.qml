// ResidentBar: 岛仔's collapsed island (常驻态) content, 1:1 with daozai (Renly1994/xiaotang-daozai, MIT): the items
// where src/bar_layout.rs puts them (dzbar.js), each drawn the way 岛仔 draws it on its 30 px bar (y 15 is the
// centre line): the battery ring with its number (src/paint.rs battery), the mascot's eyes (src/pet.rs, awake),
// the clock (PILL_CLOCK 15.5 bold, baseline 21), the weather chip (src/weather_ui.rs paint_pill_weather), the AI
// quota rings with the account's logo (src/quota_ui.rs ring / quota_rings), the song bars (paint::playback_bars),
// the focus tomato / tea cup with its countdown (src/focus_bar.rs), the unread bell (paint::bell), the performance
// gauges (src/performance_ui.rs BarStyle::Gauges) and the wireless devices (src/bluetooth_ui.rs draw_wireless_bar).
// Order: general.resident_order (settings 页面管理 常驻顺序), else 岛仔's default. Nothing here reads a hub: the
// surface hands each item its data, null when it is not shown.
//   ResidentBar { battery: { pct: 80, charging: false }; clock: "09:41"; weather: { icon, text }; quotas: [...] }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import HxUi
import "dzbar.js" as DzBar
import "dzweather.js" as DzWeather

Item {
    id: bar
    property var battery: null     // { pct (0-100 or -1 unknown), charging }
    property bool pet: false
    property string clock: ""      // "" hides the clock
    property var weather: null     // { icon, kind (dzweather.js), text ("9°"), stale } or { unset: true, text: "设置城市" }
    property var quotas: []        // [{ provider, remaining: [0-100, ...] (one or two windows) }]
    property var music: null       // { playing }
    property var timer: null       // { left (s), total (s), rest (bool) }
    property bool bell: false
    property real bellAt: 0        // ms when it rang: it swings for 0.95 s (paint.rs bell_swing)
    property var performance: null // { cpu, gpu, mem } (0-100 or -1)
    property var wireless: []      // [{ name, battery, charging, kind }] at most two
    property var order: []         // general.resident_order keys
    property bool animate: visible
    // expanding / collapsing: the battery and the clock are drawn by the pill → top bar morph (IslandSurface), the
    // other items fade as 1 - smoothstep(0, .22, p) (daozai src/app.rs:5700-5760)
    property bool handOff: false

    // 岛仔 colours (src/theme.rs, src/performance_ui.rs)
    readonly property color cWhite: "#ffffff"
    readonly property color cBatt: Qt.rgba(220 / 255, 220 / 255, 224 / 255, 1)
    readonly property color cRed: Qt.rgba(242 / 255, 48 / 255, 70 / 255, 1)
    readonly property color cRedTop: Qt.rgba(253 / 255, 104 / 255, 92 / 255, 1)
    readonly property color cCharge: Qt.rgba(33 / 255, 235 / 255, 84 / 255, 1)
    readonly property color cGray: Qt.rgba(178 / 255, 178 / 255, 186 / 255, 1)
    readonly property color cSoftGreen: Qt.rgba(118 / 255, 196 / 255, 151 / 255, 1)
    readonly property color cCard: Qt.rgba(22 / 255, 22 / 255, 24 / 255, 1)
    readonly property color cInk: Qt.rgba(236 / 255, 240 / 255, 244 / 255, 1)
    readonly property var cPerf: [Qt.rgba(99 / 255, 218 / 255, 207 / 255, 1), Qt.rgba(171 / 255, 156 / 255, 245 / 255, 1), Qt.rgba(233 / 255, 189 / 255, 117 / 255, 1)]

    property real t: 0 // seconds, for the bars, the tomato's water and the mascot's blink
    FrameAnimation { running: bar.animate && (!!bar.music && bar.music.playing || !!bar.timer || bar.pet); onTriggered: bar.t += frameTime }

    TextMetrics { id: tempTm; font.family: Dz.kFONT; font.pointSize: 15.5 * 0.75; font.weight: Font.Bold; text: bar.weather ? bar.weather.text : "" }
    TextMetrics { id: unsetTm; font.family: Dz.kFONT; font.pointSize: 11 * 0.75; font.weight: Font.Bold; text: bar.weather && bar.weather.unset ? bar.weather.text : "" }
    TextMetrics { id: clockMetrics; font.family: Dz.kFONT; font.pointSize: 15.5 * 0.75; font.weight: Font.Bold; text: bar.clock }

    // the wireless slot: bluetooth_ui.rs resident_slot / resident_width (style 0: ring + reading)
    function wirelessSlot(d) {
        if (!(d.battery >= 0))
            return 18
        const digits = d.battery < 10 ? 1 : d.battery < 100 ? 2 : 3
        return 18 + 3 + (d.charging ? 8 : 0) + digits * 5.8 + 8
    }
    readonly property real wirelessW: {
        let w = 0
        for (let i = 0; i < wireless.length; ++i)
            w += wirelessSlot(wireless[i]) + (i ? 8 : 0)
        return w
    }
    readonly property var fullOrder: {
        const saved = (order || []).filter(k => DzBar.KEYS[k] !== undefined)
        return saved.concat(DzBar.DEFAULT_ORDER.filter(k => saved.indexOf(k) < 0))
    }
    // app.rs:3520-3595: new → performance → weather widen → hide clock → wireless → custom order
    readonly property var layout: {
        const l = DzBar.make({ battery: !!battery, quotas: quotas.length, music: !!music, focus: !!timer, bell: bell, pet: pet, weather: !!weather,
                                clockWidth: clock.length > 5 ? clockMetrics.advanceWidth : 0 })
        if (performance)
            DzBar.addPerformance(l, 146)
        if (weather) // weather_ui.rs weather_pill_extra: icon 15 + gap 3 + the temperature's ink + 2 (no city: 设置城市 at 11)
            DzBar.widen(l, DzBar.WEATHER, Math.ceil(15 + 3 + (weather.unset ? unsetTm.advanceWidth : tempTm.tightBoundingRect.width) + 2) - DzBar.WEATHER_WIDTH)
        if (clock === "")
            DzBar.hideClock(l)
        if (wireless.length)
            DzBar.appendBluetooth(l, wirelessW)
        if (order && order.length)
            DzBar.reorder(l, fullOrder)
        return l
    }
    // 岛仔 bar_layout.rs Motion::step: every slot rides a Spring(360, 0.76) towards its layout x; a slot that just
    // appeared snaps there; the row is centred on this frame's actual bounds (center_offset), so items close up
    // continuously when one grows, appears or leaves instead of jumping
    property var sx: []          // spring positions per slot
    property var sv: []          // spring velocities
    property var prevOn: []      // the slot had an x in the previous target
    property real centerOffset: 0
    property bool settled: true
    property bool motionReady: false
    function stepMotion(dt) {
        const xs = layout.x, ws = layout.widths
        const k = 360, c = 2 * 0.76 * Math.sqrt(360)
        const p = sx.slice(), v = sv.slice(), was = prevOn.slice()
        let left = Infinity, right = -Infinity, still = true
        const h0 = Math.min(Math.max(dt, 0), 0.1), n = Math.max(1, Math.ceil(h0 * 480)), h = h0 / n
        for (let i = 0; i < xs.length; ++i) {
            const x = xs[i]
            if (x === null || x === undefined) { was[i] = false; continue }
            if (!motionReady || !was[i] || !animate || Theme.reducedMotion || p[i] === undefined) {
                p[i] = x; v[i] = 0
            } else {
                for (let j = 0; j < n; ++j) {
                    const a = -k * (p[i] - x) - c * v[i]
                    v[i] += a * h; p[i] += v[i] * h
                }
            }
            was[i] = true
            if (Math.abs(p[i] - x) > 0.01 || Math.abs(v[i]) > 0.5)
                still = false
            left = Math.min(left, p[i] - ws[i] / 2); right = Math.max(right, p[i] + ws[i] / 2)
        }
        sx = p; sv = v; prevOn = was
        centerOffset = left <= right ? (left + right) / 2 : 0
        motionReady = true
        settled = still
    }
    onLayoutChanged: { settled = false; stepMotion(0) }
    FrameAnimation { running: !bar.settled && bar.animate; onTriggered: bar.stepMotion(frameTime) }
    function cx(slot) {
        if (layout.x[slot] === null || layout.x[slot] === undefined)
            return width / 2
        return width / 2 + (sx[slot] !== undefined ? sx[slot] - centerOffset : layout.x[slot])
    }
    function on(slot) { return layout.x[slot] !== null && layout.x[slot] !== undefined }

    implicitWidth: layout.width
    implicitHeight: 30

    // egui Card::ring: circle_stroke puts the whole width outside the radius; arc is centred on it
    component Ring: Shape {
        id: rg
        property real cx; property real cy; property real r; property real w
        property color track: "transparent"; property color ink: "white"
        property real value: 1   // 0..1 of the arc, from 12 o'clock clockwise
        property bool outside: true
        property bool caps: false
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: rg.track; strokeWidth: rg.w; fillColor: "transparent"
            PathAngleArc { centerX: rg.cx; centerY: rg.cy; radiusX: rg.outside ? rg.r + rg.w / 2 : rg.r; radiusY: radiusX; startAngle: 0; sweepAngle: 360 }
        }
        ShapePath {
            strokeColor: rg.value > 0 ? rg.ink : "transparent"; strokeWidth: rg.w; fillColor: "transparent"
            capStyle: rg.caps ? ShapePath.RoundCap : ShapePath.FlatCap
            PathAngleArc { centerX: rg.cx; centerY: rg.cy; radiusX: rg.value >= 0.999 && rg.outside ? rg.r + rg.w / 2 : rg.r; radiusY: radiusX; startAngle: -90; sweepAngle: 360 * Math.min(1, rg.value) }
        }
    }
    // egui Card::text(x, base): the baseline at base; h: -1 left, 0 centre, 1 right
    component BText: Text {
        property real px; property real base; property real size: 11; property int h: -1
        font.family: Dz.kFONT; font.pointSize: size * 0.75; font.weight: Font.Bold
        x: px - (h < 0 ? 0 : h === 0 ? width / 2 : width)
        y: base - baselineOffset
        color: bar.cWhite
    }

    // ---- battery: paint.rs battery(cx, 15, pct, charging, 1); the morph to the top bar draws it instead (fadeBC) ----
    DzBattery {
        visible: !!bar.battery && bar.on(DzBar.BATTERY) && !bar.handOff
        cx: bar.cx(DzBar.BATTERY); cy: 15; k: 1
        pct: bar.battery ? bar.battery.pct : -1
        charging: !!bar.battery && bar.battery.charging
    }

    // ---- mascot: pet.rs draw_face, awake: two capsule eyes 3.6 wide, 4.4 + 3.6 tall, 5.6 off centre, blinking ----
    Item {
        id: petItem
        anchors.fill: parent
        visible: bar.pet && bar.on(DzBar.PET)
        readonly property real bob: Math.sin(bar.t * 1.7) * 0.35
        readonly property real blink: { // every 5.6 s, 0.18 s long (pet.rs: start 2 + hash * 2.7)
            const k = ((bar.t % 5.6) - 3.2) / 0.18
            return k >= 0 && k < 1 ? 1 - Math.sin(k * Math.PI) : 1
        }
        Repeater {
            model: 2
            Rectangle {
                required property int index
                readonly property real h: 3.6 + 4.4 * petItem.blink
                width: 3.6; height: h; radius: 1.8
                x: bar.cx(DzBar.PET) + (index ? 5.6 : -5.6) - 1.8
                y: 14.5 + petItem.bob - h / 2
                color: bar.cWhite
            }
        }
    }

    // ---- clock: paint.rs clock(x, 21, text, PILL_CLOCK) centred on its slot ----
    BText {
        objectName: "residentClock"
        visible: bar.clock !== "" && bar.on(DzBar.CLOCK) && !bar.handOff
        size: 15.5; h: 0; px: bar.cx(DzBar.CLOCK); base: 21
        text: bar.clock
    }

    // ---- weather: weather_ui.rs paint_pill_weather: icon 15 on the digits' middle, temperature 3 to its right ----
    Item {
        anchors.fill: parent
        visible: !!bar.weather && bar.on(DzBar.WEATHER)
        readonly property real lx: bar.cx(DzBar.WEATHER) - bar.layout.widths[DzBar.WEATHER] / 2
        readonly property bool unset: !!bar.weather && !!bar.weather.unset
        WeatherIcon { // 岛仔's coloured icon (weather_ui.rs icon, PILL_ICON 15)
            visible: !parent.unset
            kind: bar.weather ? (bar.weather.kind || DzWeather.kindOfGlyph(bar.weather.icon)) : "cloud"; size: 15
            x: parent.lx; y: 21 - tempTm.tightBoundingRect.height / 2 - 15 / 2 - (tempTm.tightBoundingRect.y + tempTm.tightBoundingRect.height)
        }
        Icon { // no city yet (#171): a map pin and 设置城市 in grey; a click opens 设置 → 天气 at the city field
            visible: parent.unset
            name: "map-pin"; size: 14; color: bar.cGray
            x: parent.lx; y: 15 - 7
        }
        BText {
            size: parent.unset ? 11 : 15.5; px: parent.lx + 15 + 3; base: parent.unset ? 15 + 11 * 0.36 : 21
            text: bar.weather ? bar.weather.text : ""; color: bar.weather && (bar.weather.stale || bar.weather.unset) ? bar.cGray : bar.cWhite
        }
    }
    // ---- clicks (#171): the weather chip → its page (no city: 设置 → 天气), a quota ring → AI 额度. A MouseArea takes
    // the press, so the island's own tap (open on the page the pill shows) does not also run ----
    signal weatherTapped()
    signal quotaTapped(int position)
    MouseArea {
        objectName: "residentWeatherHit"
        visible: !!bar.weather && bar.on(DzBar.WEATHER) && !bar.handOff
        x: bar.cx(DzBar.WEATHER) - width / 2; y: 0
        width: (bar.layout.widths[DzBar.WEATHER] || 0) + 8; height: 30
        cursorShape: Qt.PointingHandCursor
        onClicked: bar.weatherTapped()
    }

    // ---- AI quota: quota_ui.rs ring(x, 15, 27): one ring (stroke 3) or two (2.2, gap 1.5), the logo 12 / 10 inside ----
    // One delegate per ring position ever shown, reading bar.quotas[index], hidden when unused and never destroyed:
    // quotas is [] while the bell rings and a new array on every quota refresh. With `model: bar.quotas` each of those
    // destroyed every delegate in the same turn bar.layout (which counts the quotas) changed, and the dying rings
    // re-evaluated `q.slot` with their delegate's context already gone: "TypeError: Cannot read property 'slot' of
    // null", once per ring (#158). A ListModel that only appends adds a position without recreating the others (an
    // int model would rebuild them all when it grows).
    ListModel { id: quotaPositions }
    function growQuotaPositions() {
        while (quotaPositions.count < quotas.length)
            quotaPositions.append({})
    }
    onQuotasChanged: growQuotaPositions()
    Component.onCompleted: { growQuotaPositions(); stepMotion(0) }
    Repeater {
        model: quotaPositions
        Item {
            id: q
            required property int index
            anchors.fill: parent
            readonly property var entry: index < bar.quotas.length ? bar.quotas[index] : null
            readonly property int slot: DzBar.quotaSlot(index)
            visible: !!entry && bar.on(slot)
            readonly property var rem: entry ? (entry.remaining || []).slice(0, 2) : []
            readonly property bool dual: rem.length > 1
            readonly property real stroke: dual ? 2.2 : 3
            readonly property real radius: 27 / 2 - stroke / 2 - 1
            readonly property color main: quotaColor(entry ? entry.provider : "")
            function quotaColor(p) { // quota_ui.rs accent_color, brand
                const v = { claude: [255, 116, 26], codex: [142, 67, 255], opencode: [142, 67, 255], kiro: [142, 67, 255],
                            deepseek: [77, 107, 254], kimi: [40, 126, 255], glm: [40, 126, 255], zcode: [40, 126, 255],
                            doubao: [40, 126, 255], grokbot: [52, 221, 145], workbuddy: [52, 221, 145], gemini: [0, 213, 242],
                            minimax: [255, 43, 132] }[p] || [0, 213, 242]
                return Qt.rgba(v[0] / 255, v[1] / 255, v[2] / 255, 1)
            }
            function mix(a, b, k) { return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1) }
            Repeater {
                model: 2 // one ring per window; the second shows only for an account with two
                Ring {
                    required property int index
                    readonly property real pct: index < q.rem.length ? q.rem[index] : 0
                    visible: index < q.rem.length
                    readonly property color col: index ? q.mix(q.main, Qt.rgba(1, 1, 1, 1), 0.16) : q.main
                    cx: bar.cx(q.slot); cy: 15; r: q.radius - index * (q.stroke + 1.5); w: q.stroke
                    outside: false; caps: pct > 0 && pct < 100
                    track: q.mix(col, Qt.rgba(0, 0, 0, 1), 0.8); ink: col
                    value: Math.max(0, Math.min(100, pct)) / 100
                }
            }
            MouseArea {
                objectName: "residentQuotaHit"
                visible: q.visible && !bar.handOff
                x: bar.cx(q.slot) - 27 / 2 - 2; y: 0; width: 27 + 4; height: 30
                cursorShape: Qt.PointingHandCursor
                onClicked: bar.quotaTapped(q.index)
            }
            Image {
                readonly property real s: q.dual ? 10 : 12
                readonly property var d: q.entry || ({})
                source: d.icon ? d.icon : "assets/ai-icons/" + (["antigravity", "claude", "codex", "deepseek", "gemini", "glm", "grokbot", "kimi", "kiro", "minimax", "opencode", "workbuddy", "zcode"]
                         .indexOf(d.provider) >= 0 ? d.provider : "api-key") + ".png"
                sourceSize: Qt.size(48, 48)
                width: s; height: s; smooth: true; mipmap: true
                x: bar.cx(q.slot) - s / 2; y: 15 - s / 2
            }
        }
    }

    // ---- music: paint.rs playback_bars(x, 15): five bars 1.9 wide, 3.9 apart, 3.5 tall still, up to 11.5 playing ----
    Repeater {
        model: 5
        Rectangle {
            required property int index
            visible: !!bar.music && bar.on(DzBar.MUSIC)
            readonly property bool playing: !!bar.music && bar.music.playing
            readonly property real phase: (playing ? bar.t * (5 + index * 0.7) : 0) + index * 1.6
            readonly property real h: playing ? 3.5 + (Math.sin(phase) * 0.5 + 0.5) * 8 : 3.5
            x: bar.cx(DzBar.MUSIC) - 7.8 + index * 3.9; y: 15 - h / 2
            width: 1.9; height: h; radius: 0.95
            color: bar.cWhite
        }
    }

    // ---- focus: focus_bar.rs draw: the tomato (rest: the tea cup) 12 in from the slot's left, mm:ss 20 from its right ----
    Item {
        id: fb
        anchors.fill: parent
        visible: !!bar.timer && bar.on(DzBar.FOCUS)
        readonly property real lx: bar.cx(DzBar.FOCUS) - DzBar.FOCUS_WIDTH / 2
        readonly property real fraction: bar.timer && bar.timer.total > 0 ? Math.max(0, Math.min(1, bar.timer.left / bar.timer.total)) : 0
        readonly property bool rest: !!bar.timer && !!bar.timer.rest
        readonly property color ink: rest ? bar.cSoftGreen : bar.cRedTop
        readonly property real tx: lx + 12
        // focus_bar.rs tomato_outline: four cubic curves, x * 0.95, drawn scaled 0.82 about (tx, 15)
        readonly property var outline: {
            const curves = [[[0, -7.8], [-5, -10.4], [-11, -8.4], [-11, -0.4]], [[-11, -0.4], [-11, 5.8], [-5.5, 10], [0, 9.2]],
                            [[0, 9.2], [5.5, 10], [11, 5.8], [11, -0.4]], [[11, -0.4], [11, -8.4], [5, -10.4], [0, -7.8]]]
            const pts = []
            for (const c of curves)
                for (let i = 0; i < 16; ++i) {
                    const t = i / 16, a = 1 - t
                    const p = k => a * a * a * c[0][k] + 3 * a * a * t * c[1][k] + 3 * a * t * t * c[2][k] + t * t * t * c[3][k]
                    pts.push(Qt.point(tx + p(0) * 0.95 * 0.82, 15 + (0.7 + p(1)) * 0.82))
                }
            pts.push(pts[0])
            return pts
        }
        function mix(a, b, k) { return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1) }
        Shape { // tomato: a dim body, the water up to the remaining fraction, the outline, the leaves
            anchors.fill: parent
            visible: !fb.rest
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeColor: "transparent"; fillColor: fb.mix(bar.cCard, bar.cRedTop, 0.11); PathPolyline { path: fb.outline } }
        }
        Item { // the water: the tomato's body clipped to its lower part
            visible: !fb.rest
            clip: true
            readonly property real wy: 15 + (0.7 + 9.9 - 18.1 * fb.fraction) * 0.82
            x: 0; y: wy; width: parent.width; height: Math.max(0, 30 - wy)
            Shape {
                y: -parent.wy; width: bar.width; height: 30
                preferredRendererType: Shape.CurveRenderer
                ShapePath { strokeColor: "transparent"; fillColor: bar.cRedTop; PathPolyline { path: fb.outline } }
            }
        }
        Shape {
            anchors.fill: parent
            visible: !fb.rest
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeColor: fb.mix(bar.cRedTop, bar.cWhite, 0.08); strokeWidth: 1.2 * 0.82; fillColor: "transparent"; PathPolyline { path: fb.outline } }
            ShapePath { // leaves (focus_bar.rs tomato, y - 7.1), scaled 0.82 about (tx, 15)
                strokeColor: "transparent"; fillColor: bar.cSoftGreen
                readonly property real ly: 15 - 7.1 * 0.82
                PathPolyline { path: [Qt.point(fb.tx, 15 + (-7.1 + 0.5) * 0.82), Qt.point(fb.tx - 5 * 0.82, 15 + (-7.1 - 2.4) * 0.82), Qt.point(fb.tx - 2.8 * 0.82, 15 + (-7.1 + 1.7) * 0.82)] }
            }
            ShapePath {
                strokeColor: "transparent"; fillColor: bar.cSoftGreen
                PathPolyline { path: [Qt.point(fb.tx, 15 + (-7.1 + 0.5) * 0.82), Qt.point(fb.tx + 5.2 * 0.82, 15 + (-7.1 - 2.1) * 0.82), Qt.point(fb.tx + 2.6 * 0.82, 15 + (-7.1 + 1.8) * 0.82)] }
            }
            ShapePath {
                strokeColor: bar.cSoftGreen; strokeWidth: 0.82; fillColor: "transparent"
                PathPolyline { path: [Qt.point(fb.tx, 15 - 7.1 * 0.82), Qt.point(fb.tx + 0.8 * 0.82, 15 + (-7.1 - 3.6) * 0.82)] }
            }
        }
        Item { // tea cup (focus_bar.rs tea) while resting
            visible: fb.rest
            anchors.fill: parent
            Rectangle { x: fb.tx - 5.6; y: 15 - 1.5; width: 10; height: 7.5; radius: 2.7; color: "#f5f2ea"; border.color: bar.cWhite; border.width: 0.8 }
            Rectangle { x: fb.tx - 4.4; y: 15 - 1; width: 7.6; height: 2; radius: 1; color: fb.mix(bar.cCard, Qt.rgba(225 / 255, 170 / 255, 83 / 255, 1), fb.fraction) }
            Rectangle { x: fb.tx - 6.5; y: 15 + 7.3 - 0.4; width: 13; height: 0.8; color: "#f5f2ea" }
        }
        BText {
            size: 11; h: 0; px: fb.lx + DzBar.FOCUS_WIDTH - 20; base: 15 + 4.8; color: fb.ink
            text: {
                const s = bar.timer ? Math.max(0, Math.ceil(bar.timer.left)) : 0
                return String(Math.floor(s / 60)).padStart(2, "0") + ":" + String(s % 60).padStart(2, "0")
            }
        }
    }

    // ---- bell: paint.rs bell(x, 14) scaled 1.2 about (x, 14), the red dot at (x + 4, 9.5) r 2 ----
    Item {
        id: bellItem
        anchors.fill: parent
        visible: bar.bell && bar.on(DzBar.BELL)
        readonly property real bx: bar.cx(DzBar.BELL)
        property real swingT: 1 // 0..1 over 0.95 s
        onVisibleChanged: if (visible && bar.animate) swing.restart()
        NumberAnimation { id: swing; target: bellItem; property: "swingT"; from: 0; to: 1; duration: 950 }
        // paint.rs bell_swing: sin(t * 2 turns) * 0.48 * sqrt(1 - t) rad, about the bell's top (x, y - 5)
        readonly property real angle: swingT >= 1 ? 0 : Math.sin(swingT * 4 * Math.PI) * 0.48 * Math.sqrt(1 - swingT) * 180 / Math.PI
        Item {
            anchors.fill: parent
            transform: Rotation { origin.x: bellItem.bx; origin.y: 14 - 5 * 1.2; angle: bellItem.angle }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"; fillColor: bar.cWhite
                PathPolyline {
                    path: {
                        const x = bellItem.bx, y = 14, k = 1.2, pts = []
                        const P = (px, py) => Qt.point(x + (px - x) * k, y + (py - y) * k)
                        for (let i = 0; i <= 12; ++i) {
                            const a = Math.PI + Math.PI * i / 12
                            pts.push(P(x + 3.4 * Math.cos(a), y - 0.6 + 3.4 * Math.sin(a)))
                        }
                        pts.push(P(x + 3.6, y + 2.4), P(x + 4.6, y + 3.2), P(x - 4.6, y + 3.2), P(x - 3.6, y + 2.4))
                        return pts
                    }
                }
            }
        }
        Rectangle { x: bellItem.bx - 1.2 * 1.2; y: 14 + 4.6 * 1.2 - 1.2 * 1.2; width: 2.4 * 1.2; height: width; radius: width / 2; color: bar.cWhite }
        }
        Rectangle { x: parent.bx + 4 - 2; y: 9.5 - 2; width: 4; height: 4; radius: 2; color: Qt.rgba(1, 72 / 255, 72 / 255, 1) }
    }

    // ---- performance: performance_ui.rs BarStyle::Gauges (146): C / G / M gauges r 7 w 2.2, 49 apart, percent 11 ----
    Repeater {
        model: 3
        Item {
            id: g
            required property int index
            anchors.fill: parent
            visible: !!bar.performance && bar.on(DzBar.PERFORMANCE)
            readonly property real lx: bar.cx(DzBar.PERFORMANCE) - 146 / 2 + 1 + index * 49
            readonly property real v: bar.performance ? [bar.performance.cpu, bar.performance.gpu, bar.performance.mem][index] : -1
            readonly property color col: bar.cPerf[index]
            Ring {
                cx: g.lx + 8; cy: 15; r: 7; w: 2.2; outside: false; caps: true
                track: Qt.rgba(g.col.r, g.col.g, g.col.b, 0.12); ink: g.col
                value: g.v > 0.4 ? Math.min(100, g.v) / 100 : 0
            }
            BText { size: 7.5; h: 0; px: g.lx + 8; base: 15 + 7.5 * 0.36; text: ["C", "G", "M"][g.index]; color: g.col }
            BText { size: 11; px: g.lx + 19; base: 15 + 11 * 0.36; text: g.v >= 0 ? Math.round(g.v) + "%" : "—"; color: bar.cInk }
        }
    }

    // ---- wireless: bluetooth_ui.rs draw_wireless_bar: ring r 9 w 2 with the device icon 10, the reading beside it ----
    Repeater {
        model: bar.wireless
        Item {
            id: wd
            required property var modelData
            required property int index
            anchors.fill: parent
            visible: bar.on(DzBar.BLUETOOTH)
            readonly property real lx: {
                let l = bar.cx(DzBar.BLUETOOTH) - bar.wirelessW / 2
                for (let i = 0; i < index; ++i)
                    l += bar.wirelessSlot(bar.wireless[i]) + 8
                return l
            }
            readonly property real w: bar.wirelessSlot(modelData)
            readonly property bool hasBattery: modelData.battery >= 0
            // bluetooth_ui.rs level_color: >= 50 green, 20-49 yellow, 10-19 orange, below 10 red
            readonly property color tone: !hasBattery ? Qt.rgba(10 / 255, 132 / 255, 1, 0.9)
                                        : modelData.battery >= 50 ? "#30d158" : modelData.battery >= 20 ? "#ffc43d" : modelData.battery >= 10 ? "#ff8a3d" : "#f23046"
            Ring {
                cx: wd.lx + 9; cy: 15; r: 9 - 1; w: 2; outside: false; caps: wd.hasBattery
                track: "#242427"; ink: wd.tone
                value: wd.hasBattery ? Math.max(0.005, wd.modelData.battery / 100) : 1
            }
            Image {
                source: "assets/device-icons/" + ({ headset: "headphones-round-bold", earbuds: "earbuds", keyboard: "keyboard-bold", mouse: "mouse-bold",
                                                    gamepad: "gamepad-bold", receiver: "usb-receiver", phone: "smartphone-bold", speaker: "speaker-bold",
                                                    watch: "watch" }[wd.modelData.kind] || "bluetooth-linear") + ".png"
                sourceSize: Qt.size(48, 48)
                width: 10; height: 10; smooth: true; mipmap: true
                x: wd.lx + 9 - 5; y: 15 - 5
            }
            BText {
                visible: wd.hasBattery
                size: 9.5; h: 0; px: wd.lx + 21 + (wd.w - 21) / 2; base: 15.5 + 9.5 * 0.36
                text: wd.hasBattery ? Math.round(wd.modelData.battery) + "%" : ""; color: wd.tone
            }
        }
    }
}
