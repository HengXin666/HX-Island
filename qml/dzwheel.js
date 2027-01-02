// dzwheel.js: what one wheel event does in the expanded island (#132). The pages' own scrollables (a Flickable or
// ListView taller than its view, the frame's page body) take the wheel first by Qt's delivery; the frame's wheel sees
// an event only when none of them took it, i.e. the one under the pointer is at its edge. It then turns a page only
//   - when the pointer is over no scrollable, as before (岛仔's accumulate ≥ 8 within 0.18 s, daozai src/app.rs:3816), or
//   - over a scrollable at its edge, after a pause: the list did not just scroll and the wheel rested PAUSE ms;
// touchpad inertia (ScrollMomentum) never turns, and a touchpad gesture turns one page at most.
//   const s = W.fresh(); const d = W.decide(s, { now, delta, touchpad, phase, over }) // d: -1 back, 1 on, 0 none
// delta: angleDelta / 8 (> 0 up); phase: Qt.ScrollPhase number; over: null, or { item, y, moving } for the
// scrollable under the pointer (its contentY and whether it still moves)
.pragma library

var PAUSE = 300 // ms of wheel rest before the edge of a list hands the wheel to the pager
const MOMENTUM = 4 // Qt.ScrollMomentum
const BEGIN = 1    // Qt.ScrollBegin

function fresh() {
    return { acc: 0, last: -1e9, lastTurn: -1e9, holdUntil: 0, latched: false, seen: null, seenY: 0 }
}

function decide(s, ev) {
    const gap = ev.now - s.last
    s.last = ev.now
    if (gap > 180 || s.acc * ev.delta < 0)
        s.acc = 0 // a pause or a turn-back drops the rest (daozai src/app.rs:3838)
    if (ev.phase === BEGIN || gap > PAUSE)
        s.latched = false // a new gesture
    if (ev.phase === MOMENTUM) { // inertia after the fingers left: never a turn
        s.acc = 0
        if (ev.over)
            s.holdUntil = ev.now + PAUSE
        return 0
    }
    if (ev.over) {
        // the list scrolled since the frame last saw it (this very event may have carried it onto its edge), still
        // moves, or the wheel has not rested since: hold, and keep holding while the wheel keeps going
        const scrolled = s.seen === ev.over.item && Math.abs(s.seenY - ev.over.y) > 0.5
        s.seen = ev.over.item
        s.seenY = ev.over.y
        if (scrolled || ev.over.moving || ev.now < s.holdUntil) {
            s.holdUntil = ev.now + PAUSE
            s.acc = 0
            return 0
        }
    }
    if (s.latched) // one page per touchpad gesture
        return 0
    s.acc += ev.delta
    if (Math.abs(s.acc) >= 8 && ev.now - s.lastTurn >= 80) {
        const d = s.acc < 0 ? 1 : -1
        s.acc = 0
        s.lastTurn = ev.now
        s.latched = !!ev.touchpad
        if (ev.over) // a turn from an edge wants a fresh pause before the next one
            s.holdUntil = ev.now + PAUSE
        return d
    }
    return 0
}

// the innermost vertical scrollable under (x, y) of item: a Flickable / ListView that is interactive and taller than
// its view, found by walking childAt down from item; null over the header, the dots or a page with nothing to scroll
function scrollableAt(item, x, y) {
    let it = item, px = x, py = y, found = null
    for (let depth = 0; depth < 64 && it; ++depth) {
        if (it !== item && it.visible && it.contentHeight !== undefined && it.atYEnd !== undefined && it.interactive
                && it.contentHeight > it.height + 0.5 && (it.flickableDirection === undefined || it.flickableDirection !== 1))
            found = it // Flickable.HorizontalFlick is 1
        const c = it.childAt(px, py)
        if (!c)
            break
        const p = c.mapFromItem(it, px, py)
        px = p.x; py = p.y; it = c
    }
    return found
}

// where a list that moves in steps (a todo row, a page of devices) comes to rest after a wheel or drag moved it from
// startY to y: the next step in the direction it moved, inside [0, maxY]
function snapTarget(y, startY, step, maxY) {
    const moved = y - startY
    const t = moved > 0.5 ? Math.ceil((y - 0.5) / step) * step
            : moved < -0.5 ? Math.floor((y + 0.5) / step) * step
            : Math.round(y / step) * step
    return Math.max(0, Math.min(maxY, t))
}
