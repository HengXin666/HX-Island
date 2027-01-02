// 岛仔's island outline, ported line for line (daozai src/shape.rs sections() / outline() / edge_normal() /
// gradient_mesh() / shadow(), src/app.rs:4056-4066 flare / radius / flare_h, src/glass.rs:38-45 shadow strength).
// One closed outline: the 刘海 shoulders flaring out at the top edge, the straight walls, the round bottom corners.
// Pure functions, no Qt: DzOutline.qml draws what these return, tests/tst_dz_shape.cpp checks them against 岛仔's
// numbers.
.pragma library

var PW = 419        // daozai src/app.rs:29 展开面板宽
var PH = 140        // daozai src/app.rs:30 展开面板高
var BAR_H = 30      // daozai src/app.rs:58 收起药丸高
var FLARE = 17.6    // daozai src/app.rs:68 顶部外翻肩宽
var FLARE_H = 16    // daozai src/app.rs:69 外翻收敛高度
var RAD = 33        // daozai src/app.rs:70 底部圆角
var N_FLARE = 14    // daozai src/shape.rs sections()
var N_CORNER = 20

function lerp(a, b, t) { return a + (b - a) * t }
function clamp01(t) { return Math.max(0, Math.min(1, t)) }
// daozai src/anim.rs remap() + smoothstep()
function smoothstep(a, b, x) {
    var d = b - a
    var t = Math.abs(d) < 1e-6 ? (x >= b ? 1 : 0) : clamp01((x - a) / d)
    return t * t * (3 - 2 * t)
}

// the open progress 岛仔 shapes by (src/app.rs progress()): 0 = collapsed, 1 = the full page; not clamped
function progress(h, restH, pageH) {
    return (h - restH) / Math.max(1, pageH - restH)
}

// src/app.rs:4056-4066 for the classic skin. pill: IslandShape::Pill (胶囊, off the top edge): no shoulders and a
// capsule radius; otherwise the 刘海. w, h: the shape's current size; pc: clamp01(progress)
function params(pc, w, h, pill, pageW) {
    pc = clamp01(pc)
    var k = Math.max(0.3, Math.min(1.1, w / (pageW || PW)))
    return {
        flare: pill ? 0 : lerp(5, FLARE, pc),
        flareH: lerp(8, FLARE_H, pc),
        radius: pill ? Math.min(Math.min(w, h) * 0.5, lerp(BAR_H * 0.5, 26, pc)) : lerp(12.5, RAD * Math.min(k, 1), pc)
    }
}

// src/shape.rs sections(): [y, left x, right x] rows, top to bottom
function sections(x0, y0, x1, y1, flare, flareH, radius) {
    var w = x1 - x0, h = y1 - y0
    var r = Math.max(0, Math.min(radius, h * 0.5, w * 0.5))
    var fh = Math.max(0.5, Math.min(flareH, h * 0.5))
    var rows = []
    for (var i = 0; i <= N_FLARE; ++i) {
        var t = i / N_FLARE
        var wing = flare * Math.pow(1 - t, 2.4) // 肩部曲线：(1-t)^2.4
        rows.push([y0 + fh * t, x0 - wing, x1 + wing])
    }
    if (y1 - r > y0 + fh)
        rows.push([y1 - r, x0, x1])
    for (var j = 1; j <= N_CORNER; ++j) {
        var a = j / N_CORNER * Math.PI / 2
        rows.push([y1 - r + r * Math.sin(a), x0 + r - r * Math.cos(a), x1 - r + r * Math.cos(a)])
    }
    return rows
}

// src/shape.rs outline(): clockwise, the right side top to bottom, then the left side bottom to top
function outline(rows) {
    var pts = []
    for (var i = 0; i < rows.length; ++i)
        pts.push({ x: rows[i][2], y: rows[i][0] })
    for (var j = rows.length - 1; j >= 0; --j)
        pts.push({ x: rows[j][1], y: rows[j][0] })
    return pts
}

// src/shape.rs edge_normal(): the outward normal at a point, the two segments' normals joined so the band keeps
// its width across a corner; the ends take the shoulder's tangent only (the top edge is not feathered)
function edgeNormal(pts, i) {
    function normal(a, b) {
        var dx = b.x - a.x, dy = b.y - a.y
        var l = Math.sqrt(dx * dx + dy * dy) || 1
        return { x: dy / l, y: -dx / l }
    }
    var n = pts.length
    if (i === 0)
        return normal(pts[0], pts[1])
    if (i === n - 1)
        return normal(pts[n - 2], pts[n - 1])
    var p = normal(pts[i - 1], pts[i]), q = normal(pts[i], pts[i + 1])
    var d = 1 + p.x * q.x + p.y * q.y
    if (d < 1e-4)
        d = 1e-4
    return { x: (p.x + q.x) / d, y: (p.y + q.y) / d }
}

// The outline pushed out by `by` along edgeNormal, never above the top edge y0. 岛仔 fills the outline solid and
// adds a `feather` (1 physical px) band outside it fading to clear (gradient_mesh); a coverage-antialiased fill of
// the outline pushed out by half the feather lights the same pixels the same amount
function grown(pts, by, y0) {
    var out = []
    for (var i = 0; i < pts.length; ++i) {
        var n = edgeNormal(pts, i)
        out.push({ x: pts[i].x + n.x * by, y: Math.max(y0, pts[i].y + n.y * by) })
    }
    return out
}

// egui rounds a rect_filled box to the physical pixel grid (RectShape round_to_pixels)
function snap(x0, y0, x1, y1, feather) {
    var px = feather || 1
    function r(v) { return Math.round(v / px) * px }
    return [r(x0), r(y0), r(x1), r(y1)]
}

// egui keeps a corner radius as a whole number (CornerRadius u8) and draws it 0.4 larger (tessellate_rect)
function eguiRadius(r) {
    var n = Math.min(255, Math.max(0, Math.round(r)))
    return n > 0 ? n + 0.4 : 0
}

// 岛仔's 胶囊 (IslandShape::Pill): a rounded rectangle, every corner round (src/app.rs paint_body: rect_filled)
function roundedRows(x0, y0, x1, y1, radius) {
    var r = Math.max(0, Math.min(radius, (y1 - y0) * 0.5, (x1 - x0) * 0.5))
    var rows = []
    for (var i = N_CORNER; i >= 1; --i) { // the top corners, mirrored from the bottom ones
        var a = i / N_CORNER * Math.PI / 2
        rows.push([y0 + r - r * Math.sin(a), x0 + r - r * Math.cos(a), x1 - r + r * Math.cos(a)])
    }
    rows.push([y0 + r, x0, x1])
    if (y1 - r > y0 + r)
        rows.push([y1 - r, x0, x1])
    for (var j = 1; j <= N_CORNER; ++j) {
        var b = j / N_CORNER * Math.PI / 2
        rows.push([y1 - r + r * Math.sin(b), x0 + r - r * Math.cos(b), x1 - r + r * Math.cos(b)])
    }
    return rows
}

// The island body as one closed polygon (absolute coordinates), ready for a PathPolyline. The 刘海 hangs from the
// top edge y; the 胶囊 floats
function body(x, y, w, h, p, feather, pill) {
    var half = (feather || 1) * 0.5
    if (pill) { // egui's rect_filled snaps the box to whole physical px, then feathers across the edge
        var b = snap(x, y, x + w, y + h, feather)
        return outline(roundedRows(b[0], b[1], b[2], b[3], eguiRadius(p.radius)))
    }
    var pts = grown(outline(sections(x, y, x + w, y + h, p.flare, p.flareH, p.radius)), half, y)
    return flush(pts, y)
}

// How many fills shadow() returns at most for this feather: DzOutline keeps that many layers from the start, so
// opening does not create them on its first frames (#133)
function shadowCount(steps, pill, feather) {
    if (pill)
        return 4
    var grows = [10, 6.5, 3.5, 1.5], n = 0
    for (var l = 0; l < grows.length; ++l)
        n += Math.max(1, Math.min(steps || 4, Math.round(grows[l] * 0.9 / (feather || 1))))
    return n
}

// The hole of each shadow fill: the body's outline one physical px inside its antialiased edge. Everything inside
// is covered by the opaque body, so the nested fills are drawn as bands around it and the software rasteriser fills
// only the fade, not the whole island 39 times a frame (#133). The pill's few fills stay solid (null)
function shadowHole(x, y, w, h, p, feather, pill) {
    if (pill)
        return null
    var half = (feather || 1) * 0.5
    return flush(grown(outline(sections(x, y, x + w, y + h, p.flare, p.flareH, p.radius)), -half, y), y)
}

// the top edge is the screen's edge and is never feathered: carry both ends one px past it, so an antialiased fill
// does not grey the first pixel row
function flush(pts, y0) {
    var a = pts[0], b = pts[pts.length - 1]
    return [{ x: a.x, y: y0 - 1 }].concat(pts, [{ x: b.x, y: y0 - 1 }])
}

// src/glass.rs: thickness(PH) and shadow_alpha(0, thick) / 0.12: how much darker than the base the classic skin's
// drop shadow is (about 1.28)
function shadowK() {
    var thick = clamp01((PH - 37) / (220 - 37))
    return Math.max(0.12, Math.min(0.34, 0.12 + 0.06 * thick)) / 0.12
}

// src/shape.rs shadow() for strength smoothstep(0.1, 0.9, pc) * shadowK (src/app.rs:4077): four grown copies of the
// outline, each a translucent black fading out over grow * 0.9. Each copy's fade is drawn as nested fills, one per
// physical pixel of the fade (feather = 1 / devicePixelRatio) and at most `steps`, so the falloff reads smooth.
// Returns [{ alpha, points }] from the outermost in, empty when there is no shadow
function shadow(x, y, w, h, p, pc, steps, pill, feather) {
    var strength = smoothstep(0.1, 0.9, clamp01(pc)) * shadowK()
    var out = []
    if (strength <= 0.01)
        return out
    var layers = [[10, 0.035], [6.5, 0.05], [3.5, 0.07], [1.5, 0.09]]
    for (var l = 0; l < layers.length; ++l) {
        var grow = layers[l][0], a = layers[l][1] * strength
        if (pill) { // src/app.rs pill_shadow(): solid rounded rectangles, grown on every side
            var sb = snap(x - grow * 0.6, y - grow * 0.3, x + w + grow * 0.6, y + h + grow, feather)
            var rr = roundedRows(sb[0], sb[1], sb[2], sb[3], eguiRadius(p.radius + grow * 0.8))
            out.push({ alpha: a, points: outline(rr) })
            continue
        }
        var pts = outline(sections(x - grow * 0.6, y, x + w + grow * 0.6, y + h + grow, p.flare, p.flareH, p.radius + grow * 0.8))
        var f = grow * 0.9
        var n = Math.max(1, Math.min(steps || 4, Math.round(f / (feather || 1))))
        // the renderer keeps 8-bit alpha, so a / n rounds away most of a thin fill: spread a over the fills in whole
        // 1/255 steps instead (the fills still add up to a)
        var q = feather ? 255 : 0
        for (var s = n - 1; s >= 0; --s) {
            var as = q ? (Math.round(a * q * (n - s) / n) - Math.round(a * q * (n - s - 1) / n)) / q : a / n
            out.push({ alpha: as, points: flush(grown(pts, f * (s + 0.5) / n, y), y) })
        }
    }
    return out
}
