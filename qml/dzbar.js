// 岛仔's resident bar layout (常驻组件排布), ported 1:1 from daozai (Renly1994/xiaotang-daozai, MIT)
// src/bar_layout.rs Layout: every resident item has a slot with a fixed width, items sit 12 apart with 16 at each
// end, the row is centred on the island (x is the item's centre relative to the island's centre), and the bar is
// never narrower than 96. ResidentBar.qml draws what make() returns; tests/tst_dz_bar.cpp checks it against
// bar_layout.rs's own tests.
.pragma library

var CLOCK = 0, BATTERY = 1, QUOTA = 2, WEATHER = 5, MUSIC = 6, FOCUS = 7, BELL = 8, PET = 9, PERFORMANCE = 10, BLUETOOTH = 11
var WEATHER_WIDTH = 38                                                  // bar_layout.rs:17
var FOCUS_WIDTH = 68                                                    // focus_bar.rs:5
var WIDTHS = [44, 20, 27, 27, 27, WEATHER_WIDTH, 14, FOCUS_WIDTH, 20, 32, 0, 0] // bar_layout.rs:20
var GAP = 12, EDGE = 16, MIN_W = 96
// bar_layout.rs:22 DEFAULT_ORDER, by the keys the settings window writes (general.resident_order)
var KEYS = { battery: BATTERY, pet: PET, clock: CLOCK, weather: WEATHER, quota: QUOTA, music: MUSIC, focus: FOCUS,
             performance: PERFORMANCE, wireless: BLUETOOTH, bluetooth: BLUETOOTH }
var DEFAULT_ORDER = ["battery", "pet", "clock", "weather", "quota", "music", "focus", "performance", "wireless"]

function quotaSlot(position) { return position < 3 ? QUOTA + position : WIDTHS.length + position - 3 }

// Layout::new. o: { battery, quotas (count), music, focus, bell, pet, weather, clockWidth (measured; 44 minimum) }
function make(o) {
    var quotas = o.quotas || 0
    var widths = WIDTHS.slice()
    if (o.clockWidth > widths[CLOCK])
        widths[CLOCK] = Math.ceil(o.clockWidth) // a longer clock (seconds, 上午, a date) widens its slot
    for (var q = 3; q < quotas; ++q)
        widths.push(27)
    var x = []
    for (var i = 0; i < widths.length; ++i)
        x.push(null)
    var cursor = EDGE
    function place(width) { var c = cursor + width / 2; cursor += width + GAP; return c }
    var order = o.battery ? [BATTERY, CLOCK, QUOTA] : [QUOTA, CLOCK, BATTERY]
    for (var k = 0; k < order.length; ++k) {
        var slot = order[k]
        if (slot === BATTERY && o.battery) {
            x[BATTERY] = place(WIDTHS[BATTERY])
        } else if (slot === CLOCK) {
            if (o.pet)
                x[PET] = place(WIDTHS[PET])
            x[CLOCK] = place(WIDTHS[CLOCK])
            if (o.weather)
                x[WEATHER] = place(WIDTHS[WEATHER])
        } else if (slot === QUOTA && quotas > 0) {
            var width = quotas * 27 + (quotas - 1) * 7
            var left = place(width) - width / 2
            for (var n = 0; n < quotas; ++n)
                x[quotaSlot(n)] = left + 13.5 + n * 34
        }
    }
    var tail = [[MUSIC, o.music && !o.bell], [FOCUS, o.focus], [BELL, o.bell]]
    for (var t = 0; t < tail.length; ++t)
        if (tail[t][1])
            x[tail[t][0]] = place(WIDTHS[tail[t][0]])
    var total = cursor - GAP + EDGE
    for (var j = 0; j < x.length; ++j)
        if (x[j] !== null)
            x[j] -= total / 2
    return { width: Math.max(MIN_W, total), x: x, widths: widths, quotas: quotas }
}

function shift(l, by) {
    for (var i = 0; i < l.x.length; ++i)
        if (l.x[i] !== null)
            l.x[i] += by
}

// append_slot: the new item goes on the right, the row stays centred
function appendSlot(l, slot, width) {
    var extra = width + GAP
    shift(l, -extra / 2)
    l.width += extra
    l.widths[slot] = width
    l.x[slot] = l.width / 2 - EDGE - width / 2
}
function addPerformance(l, width) { appendSlot(l, PERFORMANCE, width) }
function appendBluetooth(l, width) { appendSlot(l, BLUETOOTH, width) }

// widen / resize: the slot grows by extra, the others step aside symmetrically
function widen(l, slot, extra) {
    if (!(extra > 0))
        return
    var center = l.x[slot]
    if (center === null || center === undefined)
        return
    for (var i = 0; i < l.x.length; ++i)
        if (i !== slot && l.x[i] !== null)
            l.x[i] += l.x[i] < center ? -extra / 2 : extra / 2
    l.widths[slot] += extra
    l.width = Math.max(MIN_W, l.width + extra)
}

function hideClock(l) {
    var center = l.x[CLOCK]
    if (center === null)
        return
    l.x[CLOCK] = null
    var removed = l.widths[CLOCK] + GAP
    l.width = Math.max(MIN_W, l.width - removed)
    for (var i = 0; i < l.x.length; ++i)
        if (l.x[i] !== null)
            l.x[i] += l.x[i] < center ? removed / 2 : -removed / 2
}

function quotaSlots(l) {
    var s = []
    for (var i = 0; i < l.quotas; ++i)
        s.push(quotaSlot(i))
    return s
}

// reorder: the listed items left to right from the row's left edge (the quota rings as one group), the bell after
// them. keys: general.resident_order, unknown keys ignored
function reorder(l, keys) {
    if (!keys || !keys.length)
        return
    var order = []
    for (var k = 0; k < keys.length; ++k) {
        var slot = KEYS[keys[k]]
        if (slot !== undefined && order.indexOf(slot) < 0)
            order.push(slot)
    }
    order.push(BELL)
    var original = l.x.slice()
    var cursor = Infinity
    for (var i = 0; i < original.length; ++i)
        if (original[i] !== null)
            cursor = Math.min(cursor, original[i] - l.widths[i] / 2)
    for (var o = 0; o < order.length; ++o) {
        var slots = order[o] === QUOTA ? quotaSlots(l) : [order[o]]
        var left = Infinity, right = -Infinity
        for (var a = 0; a < slots.length; ++a) {
            var v = original[slots[a]]
            if (v !== null && v !== undefined) {
                left = Math.min(left, v - l.widths[slots[a]] / 2)
                right = Math.max(right, v + l.widths[slots[a]] / 2)
            }
        }
        if (!isFinite(left))
            continue
        for (var b = 0; b < slots.length; ++b)
            if (original[slots[b]] !== null && original[slots[b]] !== undefined)
                l.x[slots[b]] = cursor + original[slots[b]] - left
        cursor += right - left + GAP
    }
}
