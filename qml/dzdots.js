// dzdots.js: the expanded island's page dots (岛仔's, literally) and the dock they open into under the pointer.
// Pure functions, no QML, so tests/tst_dz_dots.cpp checks them against the 岛仔 numbers.
.pragma library

// ---- 岛仔 dots: daozai src/app.rs:1403, 2913 dots_target, 6246-6330 ----
var DOT_K = 380            // daozai src/app.rs:1403 Spring::new(.., 380.0, 0.86)
var DOT_ZETA = 0.86        // daozai src/app.rs:1403
var DOT_W = 4              // daozai src/app.rs:2915 inactive target
var DOT_ON = 16            // daozai src/app.rs:2915 active target
var DOT_H = 4              // daozai src/app.rs:6254 dot_size = 4 * dot_scale
var DOT_GAP = 4            // daozai src/app.rs:6252 gap (no shortcut row)
var DOT_Y = 7.2            // daozai src/app.rs:6258 dot_y = page_height - 7.2
var DOT_GRAY = [92, 92, 96] // daozai src/app.rs:6325 inactive colour, mixed to white by remap(w, 4, 16)
var DOT_HOVER_A = 28       // daozai src/app.rs:6333 hover halo white α 28, 1 px around, r 3
var HOVER_DWELL = 0.2      // daozai src/hover_navigation.rs:11 DWELL
var HOVER_STILL = 2.0      // daozai src/hover_navigation.rs:45 a switch needs the cursor to move ≥ 2 px

// ---- the dock (owner's ask, 2027-01-01): the dots open into page icons with a fisheye ----
var DOCK_SLOT = 24         // one icon slot (岛仔's shortcut slot is 25–26, daozai src/app.rs:6265)
var DOCK_ICON = 18         // icon box, as 岛仔's shortcut icon (daozai src/app.rs:6302, 18×18)
var DOCK_A = 0.9           // fisheye peak: the icon under the cursor is 1.9×
var DOCK_SIGMA = 30        // fisheye width in px: scale = 1 + A·exp(-(dx/σ)²)
var DOCK_K = 380           // the open/close spring, the dots' own
var DOCK_ZETA = 0.86

// daozai src/anim.rs Spring::step: clamp dt to 0.1 s, sub-steps ≤ 1/480 s. s = { pos, vel, target }, changed in place
function springStep(s, dt, k, zeta) {
    const c = 2 * zeta * Math.sqrt(k)
    dt = Math.max(0, Math.min(0.1, dt))
    const n = Math.max(1, Math.ceil(dt * 480))
    const h = dt / n
    for (let i = 0; i < n; ++i) {
        const a = -k * (s.pos - s.target) - c * s.vel
        s.vel += a * h
        s.pos += s.vel * h
    }
    return s
}
function springSettled(s, scale) {
    const e = (scale || 1) * 0.001
    return Math.abs(s.pos - s.target) < e && Math.abs(s.vel) < e * 10
}
function springSnap(s, v) { s.pos = v; s.target = v; s.vel = 0; return s }

// daozai src/app.rs:2913 dots_target: the page shown 16, every other 4
function dotTarget(i, current) { return i === current ? DOT_ON : DOT_W }
// daozai src/app.rs:6325 on = remap(w, 4, 16): how white a dot is
function dotOn(w) { return Math.max(0, Math.min(1, (w - DOT_W) / (DOT_ON - DOT_W))) }

// the dots row, centred in width (daozai src/app.rs:6262-6273): { x: [left of each dot], w: [...], total }
function dotsLayout(widths, width) {
    let total = 0
    for (let i = 0; i < widths.length; ++i)
        total += Math.max(3, widths[i])
    total += DOT_GAP * Math.max(0, widths.length - 1)
    const xs = [], ws = []
    let x = (width - total) / 2
    for (let i = 0; i < widths.length; ++i) {
        const w = Math.max(3, widths[i])
        xs.push(x); ws.push(w)
        x += w + DOT_GAP
    }
    return { x: xs, w: ws, total: total }
}

function fisheye(dx, a, sigma) {
    return 1 + a * Math.exp(-(dx / sigma) * (dx / sigma))
}
// the dock under the cursor: n slots centred in width, each as wide as its icon's scale, the scale taken from the
// cursor's distance to the slot's RESTING centre (so the row does not chase its own growth, as the macOS dock).
// cursorX null: no fisheye. { c: [centre of each slot], k: [scale], total, left }
function dockLayout(n, width, cursorX) {
    const base = (width - n * DOCK_SLOT) / 2
    const ks = []
    let total = 0
    for (let i = 0; i < n; ++i) {
        const rest = base + DOCK_SLOT * (i + 0.5)
        const k = cursorX === null || cursorX === undefined ? 1 : fisheye(cursorX - rest, DOCK_A, DOCK_SIGMA)
        ks.push(k)
        total += DOCK_SLOT * k
    }
    const cs = []
    let x = (width - total) / 2
    for (let i = 0; i < n; ++i) {
        cs.push(x + DOCK_SLOT * ks[i] / 2)
        x += DOCK_SLOT * ks[i]
    }
    return { c: cs, k: ks, total: total, left: (width - total) / 2 }
}
// the slot under cursorX in the resting row (what a click or the dwell picks): -1 outside
function dockHit(n, width, cursorX) {
    const base = (width - n * DOCK_SLOT) / 2
    const i = Math.floor((cursorX - base) / DOCK_SLOT)
    return i >= 0 && i < n ? i : -1
}
// the icon under cursorX in a laid-out dock (dockLayout), magnified as drawn: -1 outside
function dockHitAt(layout, cursorX) {
    for (let i = 0; i < layout.c.length; ++i) {
        const half = DOCK_SLOT * layout.k[i] / 2
        if (cursorX >= layout.c[i] - half && cursorX < layout.c[i] + half)
            return i
    }
    return -1
}
// the dot under cursorX with 岛仔's hit boxes (w + gap, daozai src/app.rs:6328): -1 outside
function dotHit(layout, cursorX) {
    for (let i = 0; i < layout.x.length; ++i)
        if (cursorX >= layout.x[i] - DOT_GAP / 2 && cursorX < layout.x[i] + layout.w[i] + DOT_GAP / 2)
            return i
    return -1
}

// daozai src/hover_navigation.rs HoverNavigation::update, ported: st = { pending, since, selX, selY } (changed in
// place); target null = not over a page. Returns { fire: target or null, wait: seconds or null }
function dwell(st, target, x, y, now) {
    if (target === null || target === undefined) {
        st.pending = null
        return { fire: null, wait: null }
    }
    if (st.selX !== null && st.selX !== undefined) {
        if (Math.hypot(x - st.selX, y - st.selY) < HOVER_STILL)
            return { fire: null, wait: null }
        st.selX = null; st.selY = null
    }
    if (st.pending === null || st.pending === undefined || st.pending !== target || now < st.since) {
        st.pending = target; st.since = now
        return { fire: null, wait: HOVER_DWELL }
    }
    const wait = HOVER_DWELL - (now - st.since)
    if (wait > 0)
        return { fire: null, wait: wait }
    st.pending = null
    st.selX = x; st.selY = y
    return { fire: target, wait: null }
}
