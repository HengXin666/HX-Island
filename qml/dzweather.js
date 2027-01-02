.pragma library
// 岛仔's coloured weather icons 1:1 (daozai src/weather_ui.rs icon_shapes :307 and its parts :156-297, the colours
// :11-25, paint::droplet src/paint.rs:829, Card::glow src/paint.rs:235), drawn into a Canvas 2D context in 岛仔's
// local units (1 unit = 1 px at the island's scale). Dark skin only: the island is always black, so LIGHT_TONES
// (:30) is not needed. `t` is seconds for the animated icon (rain falls, snow turns, fog drifts, rays turn), or
// null for the static one (the resident pill, the 7-day and hourly rows).
//   WeatherIcon { kind: DzWeather.kind(code, day); size: 46; t: clock }

// ---- colours (weather_ui.rs:11-25) ----
var SUN = [255, 196, 72]
var SUN_CORE = [255, 168, 44]
var SUN_LIGHT = [255, 224, 120]
var MOON = [246, 236, 196]
var CLOUD = [238, 242, 250]
var CLOUD_SHADE = [160, 174, 200]
var FOG = [228, 234, 244]
var STORM = [184, 192, 214]
var STORM_SHADE = [110, 118, 146]
var RAIN = [96, 170, 255]
var SNOW = [222, 238, 255]
var BOLT = [255, 208, 64]
var NIGHT = [150, 160, 255]
var THUNDER_TINT = [176, 146, 255]

var KINDS = ["sun", "moon", "partly", "partlyNight", "cloud", "fog", "drizzle", "rain", "shower", "snow", "thunder"]

// weather.rs kind(code, day) :39 — the WMO code → 岛仔's icon kind
function kind(code, day) {
    if (code === 0) return day ? "sun" : "moon"
    if (code === 1 || code === 2) return day ? "partly" : "partlyNight"
    if (code === 3) return "cloud"
    if (code === 45 || code === 48) return "fog"
    if ([51, 53, 55, 56, 57].indexOf(code) >= 0) return "drizzle"
    if ([61, 63, 65, 66, 67].indexOf(code) >= 0) return "rain"
    if ([71, 73, 75, 77, 85, 86].indexOf(code) >= 0) return "snow"
    if (code >= 80 && code <= 82) return "shower"
    if ([95, 96, 97, 99].indexOf(code) >= 0) return "thunder"
    return "cloud"
}

// HX-Island's glyph names (weather_parse.cpp weatherIcon) → kind, for a card that carries no code
function kindOfGlyph(name) {
    return ({ "sun": "sun", "moon": "moon", "cloud-sun": "partly", "cloud-moon": "partlyNight", "cloud": "cloud",
              "cloud-fog": "fog", "cloud-drizzle": "drizzle", "cloud-rain": "rain", "cloud-sun-rain": "shower",
              "cloud-snow": "snow", "cloud-lightning": "thunder" })[name] || "cloud"
}

// the weather page's ambient tint (weather_ui.rs tint :142): the big icon's glow and the tap ripple
function tint(k) {
    switch (k) {
    case "sun": case "partly": return SUN
    case "moon": case "partlyNight": return NIGHT
    case "cloud": case "fog": return CLOUD_SHADE
    case "drizzle": case "rain": case "shower": return RAIN
    case "snow": return SNOW
    default: return THUNDER_TINT
    }
}

function rgba(c, a) { return "rgba(" + c[0] + "," + c[1] + "," + c[2] + "," + (a === undefined ? 1 : Math.max(0, Math.min(1, a))) + ")" }
function white(a255) { return "rgba(255,255,255," + a255 / 255 + ")" }
function fract(x) { return x - Math.floor(x) }

// ---- egui primitives (paint.rs Card) ----
function circle(g, x, y, r, col) { g.beginPath(); g.arc(x, y, Math.max(0, r), 0, 2 * Math.PI); g.fillStyle = col; g.fill() }
function seg(g, a, b, w, col) { g.beginPath(); g.moveTo(a[0], a[1]); g.lineTo(b[0], b[1]); g.lineWidth = w; g.lineCap = "butt"; g.strokeStyle = col; g.stroke() }
function poly(g, pts, col) { g.beginPath(); g.moveTo(pts[0][0], pts[0][1]); for (var i = 1; i < pts.length; ++i) g.lineTo(pts[i][0], pts[i][1]); g.closePath(); g.fillStyle = col; g.fill() }
function fill(g, x, y, w, h, r, col) {
    r = Math.min(r, w / 2, h / 2)
    g.beginPath()
    if (r <= 0) g.rect(x, y, w, h)
    else { g.moveTo(x + r, y); g.arcTo(x + w, y, x + w, y + h, r); g.arcTo(x + w, y + h, x, y + h, r); g.arcTo(x, y + h, x, y, r); g.arcTo(x, y, x + w, y, r); g.closePath() }
    g.fillStyle = col; g.fill()
}
// Card::glow: centre colour, 45 % of it at 0.45 r, transparent at r
function glow(g, x, y, r, c, a) {
    var grad = g.createRadialGradient(x, y, 0, x, y, r)
    grad.addColorStop(0, rgba(c, a)); grad.addColorStop(0.45, rgba(c, a * 0.45)); grad.addColorStop(1, rgba(c, 0))
    g.beginPath(); g.arc(x, y, r, 0, 2 * Math.PI); g.fillStyle = grad; g.fill()
}
function glowWhite(g, x, y, r, a255) { glow(g, x, y, r, [255, 255, 255], a255 / 255) }
// paint::droplet: a point on top, a round bottom meeting its two tangents
function droplet(g, cx, cy, size, col) {
    var r = size * 0.34, ox = cx, oy = cy + size * 0.5 - r, tipY = cy - size * 0.5
    var phi = Math.acos(Math.max(-1, Math.min(1, r / (oy - tipY))))
    var pts = [[cx, tipY]]
    for (var i = 0; i <= 20; ++i) { var b = phi + (2 * Math.PI - 2 * phi) * i / 20; pts.push([ox + r * Math.sin(b), oy - r * Math.cos(b)]) }
    poly(g, pts, col)
}

// ---- parts (weather_ui.rs :156-297) ----
function sunAt(g, cx, cy, s, spin, detail) {
    if (detail) glow(g, cx, cy, s * 1.35, SUN, 0.24)
    var width = Math.max(1.1, Math.min(3.0, s * 0.15))
    for (var i = 0; i < 8; ++i) {
        var a = spin + i * 2 * Math.PI / 8
        var r1 = i % 2 === 0 ? 1.0 : 0.86
        var a0 = [cx + Math.cos(a) * s * 0.64, cy + Math.sin(a) * s * 0.64], a1 = [cx + Math.cos(a) * s * r1, cy + Math.sin(a) * s * r1]
        seg(g, a0, a1, width, rgba(SUN))
        if (detail) { circle(g, a0[0], a0[1], width / 2, rgba(SUN)); circle(g, a1[0], a1[1], width / 2, rgba(SUN)) }
    }
    circle(g, cx, cy, s * 0.48, rgba(SUN_CORE))
    circle(g, cx - s * 0.04, cy - s * 0.04, s * 0.39, rgba(SUN_LIGHT))
    if (detail) glowWhite(g, cx - s * 0.14, cy - s * 0.14, s * 0.26, 110)
}

function crescent(g, cx, cy, s, col) {
    var outer = 0.62 * s, inner = 0.55 * s, offset = 0.30 * s
    var x = (offset * offset + outer * outer - inner * inner) / (2 * offset)
    var y = Math.sqrt(Math.max(0, outer * outer - x * x))
    var outerTop = Math.atan2(y, x), innerTop = Math.atan2(y, x - offset)
    var pts = [], back = []
    for (var i = 0; i <= 24; ++i) {
        var t = i / 24
        var a = outerTop + (2 * Math.PI - 2 * outerTop) * t, b = innerTop + (2 * Math.PI - 2 * innerTop) * t
        pts.push([cx + Math.cos(a) * outer, cy + Math.sin(a) * outer])
        back.unshift([cx + offset + Math.cos(b) * inner, cy + Math.sin(b) * inner])
    }
    poly(g, pts.concat(back), col)
}

function sparkle(g, x, y, r, col) {
    poly(g, [[x, y - r], [x + r * 0.28, y], [x, y + r], [x - r * 0.28, y]], col)
    poly(g, [[x - r, y], [x, y - r * 0.28], [x + r, y], [x, y + r * 0.28]], col)
}

function moonAt(g, cx, cy, s, t, detail) {
    if (detail) glow(g, cx, cy, s * 1.25, NIGHT, 0.20)
    crescent(g, cx - s * 0.06, cy, s, rgba(MOON))
    if (detail) {
        var tw = function (k) { return 0.55 + 0.45 * Math.sin(t * 2.2 + k) }
        sparkle(g, cx + s * 0.52, cy - s * 0.46, s * 0.17, rgba(MOON, tw(0)))
        sparkle(g, cx + s * 0.74, cy + s * 0.06, s * 0.10, rgba(MOON, tw(2.1)))
    }
}

function cloudShape(g, cx, cy, s, col) {
    circle(g, cx - s * 0.40, cy + s * 0.08, s * 0.30, col)
    circle(g, cx - s * 0.06, cy - s * 0.16, s * 0.42, col)
    circle(g, cx + s * 0.36, cy + s * 0.06, s * 0.32, col)
    fill(g, cx - s * 0.40, cy - s * 0.02, s * 0.76, s * 0.40, 0, col)
}

function cloud(g, cx, cy, s, top, shade) {
    cloudShape(g, cx + s * 0.03, cy + s * 0.09, s, rgba(shade))
    cloudShape(g, cx, cy, s, rgba(top))
}

function drops(g, cx, top, s, count, len, c, t, detail) {
    var gap = s * (count === 2 ? 0.40 : 0.32)
    for (var i = 0; i < count; ++i) {
        var x = cx - gap * (count - 1) / 2 + i * gap
        var fall, fade
        if (t !== null) { var k = fract(t * 1.6 + i * 0.37); fall = k * s * 0.22; fade = 1 - k * k }
        else { fall = i % 2 === 1 ? s * 0.08 : 0; fade = 1 }
        var y = top + fall, col = rgba(c, fade)
        if (detail) droplet(g, x - s * 0.04, y + s * len * 0.5, s * len, col)
        else seg(g, [x, y], [x - s * 0.10, y + s * len], Math.max(1.2, Math.min(2.2, s * 0.20)), col)
    }
}

function snowflake(g, cx, cy, r, spin, detail) {
    var width, branchW, at, len, open
    if (detail) { width = Math.max(1.1, Math.min(2.4, r * 0.13)); branchW = Math.max(1.0, Math.min(2.0, r * 0.11)); at = 0.55; len = 0.32; open = 0.75 }
    else { width = 1.35; branchW = 1.15; at = 0.62; len = 0.40; open = 0.85 }
    var col = rgba(SNOW)
    for (var k = 0; k < 6; ++k) {
        var a = spin + k * Math.PI / 3 - Math.PI / 2, dx = Math.cos(a), dy = Math.sin(a)
        seg(g, [cx, cy], [cx + dx * r, cy + dy * r], width, col)
        var bx = cx + dx * r * at, by = cy + dy * r * at
        for (var side = -1; side <= 1; side += 2) { var b = a + side * open; seg(g, [bx, by], [bx + Math.cos(b) * r * len, by + Math.sin(b) * r * len], branchW, col) }
        if (detail) circle(g, cx + dx * r, cy + dy * r, width * 0.55, col)
    }
    circle(g, cx, cy, width * (detail ? 1.3 : 0.9), col)
}

function bolt(g, cx, cy, s, flash) {
    var p = function (x, y) { return [cx + x * s, cy + y * s] }
    var col = rgba(BOLT, 0.6 + 0.4 * flash)
    poly(g, [p(-0.08, -0.84), p(0.56, -0.84), p(0.18, -0.06), p(-0.52, 0.06)], col)
    poly(g, [p(-0.24, -0.16), p(0.52, -0.16), p(-0.26, 0.86)], col)
}

function haze(g, cx, cy, s, t, detail) {
    var bands = detail ? [[-0.10, 1.25], [0.16, 1.55], [-0.18, 1.30], [0.10, 0.95]] : [[-0.10, 1.40], [0.14, 1.60], [-0.12, 1.20]]
    var h = Math.max(1.6, s * 0.16), gap = s * (detail ? 0.44 : 0.58)
    var top = cy - gap * (bands.length - 1) / 2
    for (var i = 0; i < bands.length; ++i) {
        var shift = t !== null ? Math.sin(t * 0.7 + i * 1.4) * s * 0.08 : 0
        var y = top + i * gap
        fill(g, cx + s * (bands[i][0] - bands[i][1] / 2) + shift, y - h / 2, s * bands[i][1], h, h / 2, rgba(FOG, 0.95 - i * 0.16))
    }
}

function droplets(g, cx, cy, s, t) {
    var bob = function (k) { return t !== null ? Math.sin(t * 2 + k) * s * 0.05 : 0 }
    droplet(g, cx - s * 0.20, cy + s * 0.12 + bob(0), s * 1.05, rgba(RAIN))
    droplet(g, cx + s * 0.46, cy - s * 0.42 + bob(1.6), s * 0.56, rgba(RAIN, 0.85))
    droplet(g, cx + s * 0.50, cy + s * 0.46 + bob(3.1), s * 0.44, rgba(RAIN, 0.7))
    if (s >= 11) circle(g, cx - s * 0.34, cy + s * 0.22, s * 0.08, white(150))
}

// icon_shapes :307 — `t` null for the static icon
function paint(g, cx, cy, size, k, t) {
    var s = size / 2, detail = size >= 22, time = t !== null ? t : 0
    var fl = t !== null ? Math.sin(t * 0.9) * s * 0.03 : 0
    switch (k) {
    case "sun": sunAt(g, cx, cy, s * 0.92, time * 0.25, detail); break
    case "moon": moonAt(g, cx - s * 0.06, cy, s * 1.08, time, detail); break
    case "partly":
        sunAt(g, cx + s * 0.28, cy - s * 0.26, s * 0.60, time * 0.25, detail)
        cloud(g, cx - s * 0.10 + fl, cy + s * 0.22, s * 0.88, CLOUD, CLOUD_SHADE); break
    case "partlyNight":
        moonAt(g, cx + s * 0.26, cy - s * 0.28, s * 0.66, time, false)
        cloud(g, cx - s * 0.10 + fl, cy + s * 0.22, s * 0.88, CLOUD, CLOUD_SHADE); break
    case "fog": haze(g, cx, cy, s, t, detail); break
    case "drizzle": droplets(g, cx, cy, s, t); break
    case "rain":
        cloud(g, cx, cy - s * 0.20, s * 0.88, STORM, STORM_SHADE)
        drops(g, cx, cy + s * 0.32, s, 3, 0.36, RAIN, t, detail); break
    case "shower":
        sunAt(g, cx + s * 0.34, cy - s * 0.40, s * 0.42, time * 0.25, false)
        cloud(g, cx - s * 0.06 + fl, cy - s * 0.14, s * 0.84, STORM, STORM_SHADE)
        drops(g, cx - s * 0.06, cy + s * 0.36, s, 2, 0.34, RAIN, t, detail); break
    case "snow": snowflake(g, cx, cy, s * 0.92, time * 0.35, detail); break
    case "thunder":
        var flash = 1
        if (t !== null) { var q = fract(t * 0.45); flash = q < 0.06 || (q >= 0.10 && q < 0.13) ? 1 : 0.6 }
        bolt(g, cx + s * 0.02, cy, s, flash); break
    default: // Kind::Cloud
        cloudShape(g, cx + s * 0.30 - fl, cy - s * 0.22, s * 0.58, rgba(CLOUD_SHADE))
        cloud(g, cx - s * 0.06 + fl, cy + s * 0.12, s * 0.90, CLOUD, CLOUD_SHADE)
    }
}

// hourly.rs :99 — a night shower in the hourly row is a small storm cloud with two rain strokes (no sun)
function paintNightShower(g, x, y) {
    cloud(g, x, y - 1, 6.4, STORM, STORM_SHADE)
    drops(g, x, y + 3, 7.4, 2, 0.34, RAIN, null, false)
}
