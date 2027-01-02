// dzglyphs.js: 岛仔's small monochrome page glyphs (daozai src/paint.rs:689 page_shortcut_icon, note 679, droplet 829,
// check 900) as SVG path data in an 18×18 box (岛仔 draws them around the box centre, so every point is +9).
// PageGlyph.qml feeds them to a Shape: vectors, so the dock's fisheye magnifies them without resampling a bitmap.
// Each glyph: { thin: strokes at 1.15 (岛仔's stroke), heavy: strokes at heavyW, fill: filled areas }.
// Pure functions, no QML (tests can read them).
.pragma library

var STROKE = 1.15 // daozai src/paint.rs:693
var BOX = 18      // daozai src/app.rs:6302 the 18×18 icon box

function n(v) { return (Math.round((v + 9) * 1000) / 1000).toString() }
function seg(a, b) { return "M" + n(a[0]) + " " + n(a[1]) + " L" + n(b[0]) + " " + n(b[1]) + " " }
function path(pts) {
    let s = "M" + n(pts[0][0]) + " " + n(pts[0][1])
    for (let i = 1; i < pts.length; ++i) s += " L" + n(pts[i][0]) + " " + n(pts[i][1])
    return s + " "
}
function poly(pts) { return path(pts) + "Z " }
// c.stroke(x, y, w, h, r = 1): a rounded rectangle outline (daozai src/paint.rs:180)
function outline(x, y, w, h) {
    const r = 1
    return "M" + n(x + r) + " " + n(y) + " L" + n(x + w - r) + " " + n(y) + " A1 1 0 0 1 " + n(x + w) + " " + n(y + r)
        + " L" + n(x + w) + " " + n(y + h - r) + " A1 1 0 0 1 " + n(x + w - r) + " " + n(y + h)
        + " L" + n(x + r) + " " + n(y + h) + " A1 1 0 0 1 " + n(x) + " " + n(y + h - r)
        + " L" + n(x) + " " + n(y + r) + " A1 1 0 0 1 " + n(x + r) + " " + n(y) + " Z "
}
function circle(x, y, r) { // as two half arcs (a closed subpath: a ring when stroked, a disc when filled)
    return "M" + n(x - r) + " " + n(y) + " A" + r + " " + r + " 0 1 0 " + n(x + r) + " " + n(y)
        + " A" + r + " " + r + " 0 1 0 " + n(x - r) + " " + n(y) + " Z "
}

function glyph(key) {
    let thin = "", heavy = "", heavyW = 0, fill = ""
    switch (key) {
    case "music": { // note(0, 0, 12) daozai src/paint.rs:679
        const s = 12
        fill = circle(-s * 0.24, s * 0.28, s * 0.14) + circle(s * 0.26, s * 0.18, s * 0.14)
            + poly([[-s * 0.11 - 0.8, -s * 0.30], [s * 0.39 + 0.8, -s * 0.42], [s * 0.39 + 0.8, -s * 0.30], [-s * 0.11 - 0.8, -s * 0.18]])
        heavy = seg([-s * 0.11, s * 0.28], [-s * 0.11, -s * 0.30]) + seg([s * 0.39, s * 0.18], [s * 0.39, -s * 0.42])
        heavyW = 1.6
        break }
    case "focus":
        thin = circle(0, 1, 4.6) + seg([-1.8, -5.8], [1.8, -5.8]) + seg([0, -5.8], [0, -3.8]) + path([[0, -1.5], [0, 1], [1.7, 2.1]])
        break
    case "health": { // droplet(0, 0, 11) daozai src/paint.rs:829
        const size = 11, r = size * 0.34, cy = size * 0.5 - r, ty = -size * 0.5
        const phi = Math.acos(Math.max(-1, Math.min(1, r / (cy - ty))))
        const pts = [[0, ty]]
        for (let i = 0; i <= 20; ++i) { const b = phi + (2 * Math.PI - 2 * phi) * i / 20; pts.push([r * Math.sin(b), cy - r * Math.cos(b)]) }
        fill = poly(pts)
        break }
    case "shelf":
        thin = outline(-5.2, -1.8, 10.4, 6.7) + outline(-6, -5, 12, 3.2) + seg([-1.4, 0.5], [1.4, 0.5])
        break
    case "tasks": // check(0, 0.2, 4, 1) daozai src/paint.rs:900
        thin = outline(-4.4, -4.8, 8.8, 10) + seg([-1.8, -5.4], [1.8, -5.4])
            + path([[-4 * 0.45, 0.2 + 4 * 0.02], [-4 * 0.12, 0.2 + 4 * 0.34], [4 * 0.48, 0.2 - 4 * 0.32]])
        break
    case "mail":
        thin = outline(-6, -4.2, 12, 8.4) + path([[-5.6, -3.5], [0, 0.8], [5.6, -3.5]])
        break
    case "quota":
        thin = poly([[0, -5.8], [1.6, -1.6], [5.8, 0], [1.6, 1.6], [0, 5.8], [-1.6, 1.6], [-5.8, 0], [-1.6, -1.6]])
        break
    case "calendar":
        thin = outline(-5.2, -4.2, 10.4, 9.7) + seg([-5.2, -1.3], [5.2, -1.3]) + seg([-2.5, -5.5], [-2.5, -3]) + seg([2.5, -5.5], [2.5, -3])
        fill = circle(-2.1, 1.6, 0.65) + circle(0, 1.6, 0.65) + circle(2.1, 1.6, 0.65)
        break
    case "weather":
        thin = circle(0, 0, 2.8)
        for (let i = 0; i < 8; ++i) { const a = i * Math.PI / 4; thin += seg([Math.cos(a) * 4.4, Math.sin(a) * 4.4], [Math.cos(a) * 6, Math.sin(a) * 6]) }
        break
    case "performance":
        thin = outline(-5.8, -4.6, 11.6, 9.2) + path([[-4.1, 0.5], [-2.2, 0.5], [-1, -2.3], [1, 2.4], [2, 0.2], [4.1, 0.2]])
        break
    case "wireless":
        thin = path([[0, -6], [4, -2.9], [-3.8, 3.2]]) + path([[0, -6], [0, 6], [4, 2.9], [-3.8, -3.2]])
        break
    case "time-island":
        thin = path([[-4.6, 1], [-4.6, -0.6], [-4.1, -2.6], [-2.8, -4.1], [-1.4, -4.8], [0, -5], [1.4, -4.8], [2.8, -4.1], [4.1, -2.6], [4.6, -0.6], [4.6, 1]])
            + path([[0, -3], [0, -0.3], [1.9, -1.6]]) + seg([-6, 1.2], [6, 1.2]) + seg([-3.5, 3.4], [3.5, 3.4]) + seg([-1.4, 5.5], [1.4, 5.5])
        break
    case "hx-apps": // 岛仔's 工作台 slot draws only its fallback box (daozai src/paint.rs:758); the owner's HX apps get
        // a 2×2 app grid in the same line family: the fallback box's 11 px extent, 1.15 stroke, r 1
        thin = outline(-5.5, -5.5, 4.4, 4.4) + outline(1.1, -5.5, 4.4, 4.4) + outline(-5.5, 1.1, 4.4, 4.4) + outline(1.1, 1.1, 4.4, 4.4)
        break
    case "tray": // a page 岛仔 has no glyph for: its three bars, stroke 1.7 (daozai src/app.rs:6312)
        heavy = seg([-5, 4], [-5, 1]) + seg([0, 4], [0, -4]) + seg([5, 4], [5, -1])
        heavyW = 1.7
        break
    default: // daozai src/paint.rs:758
        thin = outline(-5.5, -4.5, 11, 9)
    }
    return { thin: thin, heavy: heavy, heavyW: heavyW, fill: fill }
}

// every key the registry names (island.js daozaiPages + the tray): the shots and the test walk these
var KEYS = ["music", "focus", "health", "shelf", "tasks", "mail", "quota", "calendar", "weather", "time-island",
            "performance", "wireless", "hx-apps", "tray"]
