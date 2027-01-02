// AmbientLight: 音乐氛围光 (#v1, #134). The playing song's light along a track, in one of six styles, driven by the
// real output at 60 frames a second (AudioLevels: 32 log bands `fine`, each against its own peak, `level`, `bass`,
// `beats` and the beat's falling `pulse`) or, in the settings preview, by DemoAudio.
//   track "island": the 岛仔 outline of `islandBox` (dzshape.js: shoulders, walls, round bottom), light going outward,
//                   its reach the 岛仔 message light's (daozai src/message_light.rs REACH = 15)
//   track "line":   from `lineFrom` to `lineTo`, light going towards `inward` (a screen edge, the bottom strip);
//                   `phaseOffset` / `phaseSpan` place this line on the whole ring so four edges flow as one
// Styles: ring 圆环频谱 (the default: 64 bars standing out of the track, mirrored, bass in the middle, and a ring
// bursting outward on each beat, like a music visualiser around an album cover), halo 柔光呼吸 (breathes with
// loudness, bass and the beat), ripple 节拍涟漪 (a ring runs outward on each beat, as far as the beat is strong),
// bars 频谱线 (the 32 bands along the track, bass in the middle), ribbon 流光 (palette colours flowing along the
// track, faster when loud), sparkle 星光粒子 (sparks leave the track on highs and beats).
// Data (#173): with an HX-UI-Qt HxAudioAnalyzer (`analyzer`, or the audio's own `analyzer`: AudioLevels feeds one
// from the same capture) the bands, beat pulse and beats are HX-UI-Qt's (64 bands, its attack / release and kick
// detection), so every style moves like HX-UI-Qt's visualisers; without one, AudioLevels' own `fine` / `pulse`.
// `intensity` runs to 2 (200 %: longer bars, further rings), `sensitivity` 0.5..2 scales what was measured.
// Idle costs nothing: it asks AudioLevels for sound only while `on` and a song plays and its window is shown; with no
// sound it draws nothing, runs no animation and its repeaters are empty.
//   AmbientLight { audio: audioLevels; card: playingSong; style: "ripple"; track: "island"; islandBox: ... }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import "dzshape.js" as DzShape

Item {
    id: root
    property var audio: null            // AudioLevels, or DemoAudio in the settings preview
    property var card: null            // the playing song, or null
    property bool on: true
    property string style: "ring"      // ring | halo | ripple | bars | ribbon | sparkle
    property real intensity: 0.7       // 0.1..2
    property real sensitivity: 1       // 0.5..2: scales the measured bands and beat
    property QtObject analyzer: null   // an HxAudioAnalyzer; falls back to audio.analyzer
    property var colors: ["#ffffff", "#ffffff", "#ffffff"]
    property string track: "island"    // island | line
    property rect islandBox: Qt.rect(0, 0, 0, 0)
    property real progress: 0          // the island's open progress (its shoulders and radius follow it)
    property bool pill: false
    property point lineFrom: Qt.point(0, height)
    property point lineTo: Qt.point(width, height)
    property point inward: Qt.point(0, -1)
    property real phaseOffset: 0
    property real phaseSpan: 1
    property real reach: track === "island" ? 15 : 56 // daozai src/message_light.rs:24 REACH
    // a straight track gets a bar about every 14 px (a 2560 px edge: 160 bars), so bars are bars, not 4 px dots
    property int samples: track === "line" ? Math.max(48, Math.min(160, Math.round(Math.hypot(lineTo.x - lineFrom.x, lineTo.y - lineFrom.y) / 14)))
                        : style === "ring" ? 64 : 72

    readonly property bool wanted: on && !!card && !!audio && (!Window.window || Window.window.visible)
    readonly property bool live: wanted && !!audio.available && !!audio.audible
    readonly property QtObject an: analyzer ? analyzer : audio && audio.analyzer ? audio.analyzer : null
    readonly property real sens: Math.max(0.5, Math.min(2, sensitivity))
    readonly property var fine: !live ? [] : an ? an.bands : audio.fine ? audio.fine : []
    readonly property real level: !live ? 0 : Math.min(1, (an ? an.rms * 2 : audio.level) * sens)
    readonly property real bass: !live ? 0 : Math.min(1, (an ? an.bass : audio.bass) * sens)
    property int anBeats: 0 // HX-UI-Qt's kicks (HxAudioAnalyzer.beat), counted like AudioLevels.beats
    property real anStrength: 1
    Connections {
        target: root.live ? root.an : null
        ignoreUnknownSignals: true
        function onBeat(strength) { root.anStrength = strength; root.anBeats++ }
    }
    readonly property int beats: !live ? 0 : an ? anBeats : audio.beats
    // the last beat: jumps on it, then falls off
    readonly property real pulse: !live ? 0 : Math.min(1, (an ? an.beatPulse : audio.pulse || 0) * sens)
    readonly property real k: Math.max(0.05, Math.min(2, intensity))
    readonly property real high: {
        const f = fine, n = f.length
        let s = 0
        for (let i = Math.floor(n * 0.6); i < n; ++i)
            s += f[i]
        return n ? s / (n - Math.floor(n * 0.6)) : 0
    }

    opacity: live ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 450 } }
    visible: opacity > 0

    onWantedChanged: if (audio && audio.request) audio.request(root, wanted, wanted ? card.id || "" : "")
    // the playing card switched to another player while lit: follow its sink (#117)
    readonly property string sourceId: card ? card.id || "" : ""
    onSourceIdChanged: if (wanted && audio && audio.request) audio.request(root, true, sourceId)
    Component.onCompleted: if (wanted && audio.request) audio.request(root, true, card.id || "")
    Component.onDestruction: if (audio && audio.request) audio.request(root, false, "")

    // ---- colours ----
    function rgb(c) { const q = Qt.color(c); return [q.r, q.g, q.b] }
    readonly property var rgbs: [rgb(colors[0] || "#ffffff"), rgb(colors[1] || colors[0] || "#ffffff"), rgb(colors[2] || colors[0] || "#ffffff")]
    // the palette as a loop: t in 0..1 runs colour 0 -> 1 -> 2 -> 0
    function tint(t, a) {
        t = ((t % 1) + 1) % 1 * 3
        const i = Math.floor(t), f = t - i, p = rgbs[i % 3], q = rgbs[(i + 1) % 3]
        return Qt.rgba(p[0] + (q[0] - p[0]) * f, p[1] + (q[1] - p[1]) * f, p[2] + (q[2] - p[2]) * f, a)
    }

    // ---- the track: `samples` points evenly spaced, each with its outward (light-side) unit normal ----
    function rawTrack() {
        if (track === "island") {
            const b = islandBox
            if (b.width < 2 || b.height < 2)
                return []
            const p = DzShape.params(progress, b.width, b.height, pill)
            const pts = pill ? DzShape.outline(DzShape.roundedRows(b.x, b.y, b.x + b.width, b.y + b.height, p.radius))
                             : DzShape.outline(DzShape.sections(b.x, b.y, b.x + b.width, b.y + b.height, p.flare, p.flareH, p.radius))
            const out = []
            for (let i = 0; i < pts.length; ++i) {
                const n = DzShape.edgeNormal(pts, i), l = Math.hypot(n.x, n.y) || 1
                out.push({ x: pts[i].x, y: pts[i].y, nx: n.x / l, ny: n.y / l })
            }
            return out
        }
        const l = Math.hypot(inward.x, inward.y) || 1
        return [{ x: lineFrom.x, y: lineFrom.y, nx: inward.x / l, ny: inward.y / l },
                { x: lineTo.x, y: lineTo.y, nx: inward.x / l, ny: inward.y / l }]
    }
    readonly property var points: {
        const raw = rawTrack()
        if (raw.length < 2)
            return []
        const acc = [0]
        for (let i = 1; i < raw.length; ++i)
            acc.push(acc[i - 1] + Math.hypot(raw[i].x - raw[i - 1].x, raw[i].y - raw[i - 1].y))
        const total = acc[acc.length - 1] || 1, out = []
        let j = 0
        for (let s = 0; s < samples; ++s) {
            const u = s / (samples - 1), at = u * total
            while (j < raw.length - 2 && acc[j + 1] < at)
                ++j
            const seg = (acc[j + 1] - acc[j]) || 1, f = Math.max(0, Math.min(1, (at - acc[j]) / seg))
            const a = raw[j], b = raw[j + 1]
            let nx = a.nx + (b.nx - a.nx) * f, ny = a.ny + (b.ny - a.ny) * f
            const nl = Math.hypot(nx, ny) || 1
            out.push({ x: a.x + (b.x - a.x) * f, y: a.y + (b.y - a.y) * f, nx: nx / nl, ny: ny / nl, u: u })
        }
        return out
    }
    readonly property real trackLength: {
        let s = 0
        for (let i = 1; i < points.length; ++i)
            s += Math.hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y)
        return s
    }
    // the track pushed `by` px towards the light side (never above the screen's top edge for the island)
    function offsetPath(by) {
        const out = []
        const top = track === "island" && !pill ? islandBox.y : -1e9
        for (let i = 0; i < points.length; ++i) {
            const p = points[i]
            out.push(Qt.point(p.x + p.nx * by, Math.max(top, p.y + p.ny * by)))
        }
        return out
    }
    // the band a point shows: bass in the middle of the track, highs at its ends
    function bandAt(u) {
        const n = fine.length
        return n ? Math.min(1.3, (fine[Math.min(n - 1, Math.floor(Math.abs(2 * u - 1) * n))] || 0) * sens) : 0
    }

    // ---- halo 柔光呼吸: 岛仔's glow profile (message_light.rs GLOW) as stacked strokes, breathing with the sound ----
    Shape {
        id: halo
        anchors.fill: parent
        visible: root.style === "halo" && root.live && root.track === "island"
        preferredRendererType: Shape.CurveRenderer
        readonly property real breath: root.breath
        readonly property real sc: root.reach / 15 // fixed: a frame only fades the strokes, it never re-tessellates them
        opacity: breath
        ShapePath { strokeWidth: 6 * halo.sc; strokeColor: root.tint(0.0, 0.10); fillColor: "transparent"; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: halo.visible ? root.offsetPath(10 * halo.sc) : [] } }
        ShapePath { strokeWidth: 5 * halo.sc; strokeColor: root.tint(0.33, 0.22); fillColor: "transparent"; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: halo.visible ? root.offsetPath(6 * halo.sc) : [] } }
        ShapePath { strokeWidth: 4 * halo.sc; strokeColor: root.tint(0.66, 0.34); fillColor: "transparent"; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: halo.visible ? root.offsetPath(3 * halo.sc) : [] } }
        ShapePath { strokeWidth: 2.4; strokeColor: root.tint(0.0, 0.62); fillColor: "transparent"; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: halo.visible ? root.offsetPath(0.6) : [] } }
    }

    // ---- ripple 节拍涟漪: each beat sends a ring outward from the track ----
    property int rippleNext: 0
    property real rippleStrength: 1 // the beat that started the newest ring: a harder hit runs further and brighter
    readonly property bool rippling: (style === "ripple" || style === "ring") && live
    onBeatsChanged: {
        if (!live)
            return
        if (style === "ripple" || style === "ring") {
            rippleStrength = Math.max(0.35, an ? Math.min(1, anStrength * sens) : pulse)
            rippleNext++ // ring (rippleNext - 1) % 4 runs
        } else if (style === "sparkle") {
            sparks.burst(Math.round(6 + 14 * pulse))
        }
    }
    Repeater {
        id: ripples
        model: root.rippling && root.track === "island" ? 4 : 0
        Shape {
            id: ring
            required property int index
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            property real d: 0
            property real hit: 1
            visible: run.running
            Connections {
                target: root
                function onRippleNextChanged() {
                    if ((root.rippleNext - 1) % 4 === ring.index) {
                        ring.hit = root.rippleStrength
                        run.restart()
                    }
                }
            }
            ParallelAnimation {
                id: run
                NumberAnimation { target: ring; property: "d"; from: root.style === "ring" ? root.reach * 0.35 : 0
                                  to: root.reach * (0.8 + root.k) * (0.6 + 0.8 * ring.hit); duration: 700; easing.type: Easing.OutCubic }
                NumberAnimation { target: ring; property: "opacity"; from: Math.min(1, (0.45 + 0.55 * root.k) * (0.5 + 0.7 * ring.hit)); to: 0; duration: 700; easing.type: Easing.InQuad }
            }
            ShapePath { strokeWidth: 1.2 + 1.6 * ring.hit; strokeColor: root.tint(ring.index / 4, 0.95); fillColor: "transparent"
                        PathPolyline { path: ring.visible ? root.offsetPath(ring.d) : [] } }
        }
    }
    Shape { // the track itself glows between beats and flashes on one
        anchors.fill: parent
        visible: root.rippling && root.track === "island"
        preferredRendererType: Shape.CurveRenderer
        opacity: Math.min(1, 0.2 + (0.3 * root.bass + 0.7 * root.pulse) * (0.4 + root.k))
        ShapePath { strokeWidth: 1.4 + 1.6 * root.pulse; strokeColor: root.tint(0, 0.85); fillColor: "transparent"
                    PathPolyline { path: root.rippling && root.track === "island" ? root.offsetPath(0.8) : [] } }
    }

    // ---- bars 频谱线 / ring 圆环频谱: one bar per point, its band's level, standing out of the track. The ring's bars
    // are mirrored (bass in the middle, highs at both ends), coloured by band, and kick up with the beat ----
    // every bar kicks on the beat (#173: the flash used to fade out towards the highs, and the straight-track bars
    // ignored the beat altogether)
    readonly property real barStep: points.length > 1 ? trackLength / (points.length - 1) : 4
    Repeater {
        objectName: "bars"
        model: (root.style === "bars" || root.style === "ring") && root.live ? root.points.length : 0
        Rectangle {
            required property int index
            readonly property var p: root.points[index] || ({ x: 0, y: 0, nx: 0, ny: 1, u: 0 })
            readonly property real side: Math.abs(2 * p.u - 1) // 0 in the middle (bass) .. 1 at the ends (air)
            readonly property bool ring: root.style === "ring"
            readonly property real v: root.bandAt(p.u) * (0.75 + 0.55 * root.pulse)
            width: root.track === "island" ? (ring ? 2.4 : 2) : Math.max(3, Math.min(10, root.barStep * 0.55))
            height: (ring ? 2 : 1.5) + Math.min(1.3, v) * root.reach * (0.6 + root.k)
            radius: width / 2
            x: p.x - width / 2
            y: p.y
            transformOrigin: Item.Top
            rotation: Math.atan2(p.ny, p.nx) * 180 / Math.PI - 90
            opacity: Math.min(1, (ring ? 0.55 : 0.6) + 0.45 * Math.min(1, v) + 0.3 * root.pulse) // keeps the colour (material)
            color: root.tint(root.phaseOffset + (ring ? side * 0.66 : p.u) * root.phaseSpan, 1)
            antialiasing: true
        }
    }

    // ---- ribbon 流光: the palette flowing along the track, a soft band under a bright core ----
    property real flow: 0
    NumberAnimation {
        target: root; property: "flow"
        from: 0; to: 1; loops: Animation.Infinite
        duration: 6000
        running: root.style === "ribbon" && root.live
    }
    readonly property real breath: Math.min(1, (0.12 + 0.25 * level + 0.45 * bass + 0.8 * pulse) * (0.45 + k))

    // ---- a straight track (a screen edge, the bottom strip): one strip along it, local +y pointing inward. The line
    // runs so that its left-hand side is the inside (top edge left to right, bottom edge right to left) ----
    Item {
        id: strip
        readonly property bool shown: root.track === "line" && root.live && root.style !== "bars" && root.style !== "sparkle"
        visible: shown
        x: root.lineFrom.x
        y: root.lineFrom.y
        width: Math.hypot(root.lineTo.x - root.lineFrom.x, root.lineTo.y - root.lineFrom.y)
        transformOrigin: Item.TopLeft
        rotation: Math.atan2(root.lineTo.y - root.lineFrom.y, root.lineTo.x - root.lineFrom.x) * 180 / Math.PI
        // the palette along the strip (flowing for ribbon), as a horizontal gradient
        component Along: Rectangle {
            id: along
            property real alpha: 1
            property real shift: 0
            function c(i) { return root.tint(root.phaseOffset + i / 6 * root.phaseSpan - shift, alpha) }
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0 / 6; color: along.c(0) }
                GradientStop { position: 1 / 6; color: along.c(1) }
                GradientStop { position: 2 / 6; color: along.c(2) }
                GradientStop { position: 3 / 6; color: along.c(3) }
                GradientStop { position: 4 / 6; color: along.c(4) }
                GradientStop { position: 5 / 6; color: along.c(5) }
                GradientStop { position: 6 / 6; color: along.c(6) }
            }
        }
        // light falling off inward, in one colour
        component Falloff: Rectangle {
            id: fall
            property color tone: "white"
            property real alpha: 0.6
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(fall.tone.r, fall.tone.g, fall.tone.b, fall.alpha) }
                GradientStop { position: 0.35; color: Qt.rgba(fall.tone.r, fall.tone.g, fall.tone.b, fall.alpha * 0.4) }
                GradientStop { position: 1; color: Qt.rgba(fall.tone.r, fall.tone.g, fall.tone.b, 0) }
            }
        }
        // halo 柔光呼吸
        Falloff {
            visible: root.style === "halo"
            width: parent.width
            height: root.reach * (0.35 + 0.9 * root.breath)
            tone: root.tint(root.phaseOffset + root.phaseSpan / 2, 1)
            alpha: 0.25 + 0.6 * root.breath
        }
        Along { visible: root.style === "halo"; width: parent.width; height: 2; alpha: 0.35 + 0.6 * root.breath }
        // ripple 节拍涟漪: a soft band runs inward on each beat
        Repeater {
            model: root.rippling && strip.shown ? 4 : 0
            Falloff {
                id: band
                required property int index
                property real d: 0
                property real hit: 1
                width: strip.width
                height: root.reach * 0.6
                y: d
                opacity: 0
                tone: root.tint(root.phaseOffset + index / 4, 1)
                alpha: 0.75
                Connections {
                    target: root
                    function onRippleNextChanged() {
                        if ((root.rippleNext - 1) % 4 === band.index) {
                            band.hit = root.rippleStrength
                            bandRun.restart()
                        }
                    }
                }
                ParallelAnimation {
                    id: bandRun
                    NumberAnimation { target: band; property: "d"; from: 0; to: root.reach * (0.3 + 0.6 * root.k) * (0.6 + 0.8 * band.hit); duration: 700; easing.type: Easing.OutCubic }
                    NumberAnimation { target: band; property: "opacity"; from: Math.min(1, (0.45 + 0.55 * root.k) * (0.5 + 0.7 * band.hit)); to: 0; duration: 700; easing.type: Easing.InQuad }
                }
            }
        }
        Along { visible: root.rippling; width: parent.width; height: 1.5 + 2 * root.pulse; alpha: Math.min(1, 0.3 + (0.3 * root.bass + 0.6 * root.pulse) * root.k) }
        // ribbon 流光: the palette flowing along the edge, thicker when loud
        Along {
            visible: root.style === "ribbon"
            width: parent.width
            height: Math.max(2, (0.2 * root.level + 0.4 * root.bass + 0.7 * root.pulse) * root.reach * 0.35 * (0.5 + root.k)) * 2.6
            alpha: 0.18; shift: root.flow
        }
        Along {
            visible: root.style === "ribbon"
            width: parent.width
            height: Math.max(1.5, (0.2 * root.level + 0.4 * root.bass + 0.7 * root.pulse) * root.reach * 0.35 * (0.5 + root.k))
            alpha: 0.9; shift: root.flow
        }
    }
    Repeater {
        // every other point: half the items, the same curve at this size
        model: root.style === "ribbon" && root.live && root.track === "island" ? Math.max(0, Math.floor((root.points.length - 1) / 2)) : 0
        Item {
            id: seg
            required property int index
            readonly property var a: root.points[2 * index]
            readonly property var b: root.points[Math.min(root.points.length - 1, 2 * index + 2)]
            readonly property real thick: 2 + (0.2 * root.level + 0.4 * root.bass + 0.7 * root.pulse) * root.reach * 0.55 * (0.5 + root.k)
            readonly property real t: root.phaseOffset + a.u * root.phaseSpan - root.flow
            x: a.x
            y: a.y
            rotation: Math.atan2(b.y - a.y, b.x - a.x) * 180 / Math.PI
            transformOrigin: Item.TopLeft
            Rectangle { // soft band on the light side
                x: -0.5; width: Math.hypot(seg.b.x - seg.a.x, seg.b.y - seg.a.y) + 1
                height: seg.thick * 2.2
                y: root.track === "island" ? -height + 0.5 : -height / 2 // the outline runs clockwise: its light side is local -y
                color: root.tint(seg.t, 0.22)
            }
            Rectangle { // core
                x: -0.5; width: Math.hypot(seg.b.x - seg.a.x, seg.b.y - seg.a.y) + 1
                height: Math.max(1.5, seg.thick * 0.55)
                y: root.track === "island" ? -height + 0.5 : -height / 2 // the outline runs clockwise: its light side is local -y
                color: root.tint(seg.t, 0.85)
            }
        }
    }

    // ---- sparkle 星光粒子: sparks leave the track on highs and beats, drift out and fade ----
    Item {
        id: sparks
        anchors.fill: parent
        visible: root.style === "sparkle" && root.live
        readonly property int pool: 36
        property var sparkState: []
        property real carry: 0
        function spawn() {
            const pts = root.points
            if (!pts.length)
                return
            for (let i = 0; i < pool; ++i) {
                const s = sparkState[i]
                if (s && s.life > 0)
                    continue
                const p = pts[Math.floor(Math.random() * pts.length)]
                const side = (Math.random() - 0.5) * 0.9
                sparkState[i] = { x: p.x, y: p.y, vx: (p.nx - p.ny * side) * (18 + 40 * Math.random()) * (0.6 + root.k),
                             vy: (p.ny + p.nx * side) * (18 + 40 * Math.random()) * (0.6 + root.k), life: 1,
                             t: Math.random(), size: 1.5 + 2.5 * Math.random() }
                return
            }
        }
        function burst(n) { for (let i = 0; i < n; ++i) spawn() }
        Repeater {
            id: sparkItems
            model: sparks.visible ? sparks.pool : 0
            Rectangle { width: 3; height: 3; radius: width / 2; opacity: 0; antialiasing: true }
        }
        FrameAnimation {
            running: sparks.visible
            onTriggered: {
                const dt = Math.min(0.05, frameTime)
                sparks.carry += dt * (2 + 30 * root.high * root.k + 40 * root.pulse * root.k)
                while (sparks.carry >= 1) { sparks.spawn(); sparks.carry -= 1 }
                for (let i = 0; i < sparkItems.count; ++i) {
                    const s = sparks.sparkState[i], it = sparkItems.itemAt(i)
                    if (!it)
                        continue
                    if (!s || s.life <= 0) { it.opacity = 0; continue }
                    s.x += s.vx * dt; s.y += s.vy * dt; s.life -= dt / 1.1
                    it.width = it.height = s.size * (0.6 + 0.6 * s.life)
                    it.x = s.x - it.width / 2; it.y = s.y - it.height / 2
                    it.color = root.tint(s.t, 1)
                    it.opacity = Math.max(0, s.life) * (0.5 + 0.5 * root.k)
                }
            }
        }
    }
}
