// island.js: how a card maps onto the island (which page and compact elements it uses), shared by the views.
.pragma library

// media | voice | proxy | approval | reminder | progress | stat
function template(c) {
    if (!c)
        return ""
    if (c.provider === "voice" || c.kind === "voice")
        return "voice"
    if (c.kind === "toggle")
        return "proxy"
    return ["media", "approval", "reminder", "progress"].indexOf(c.kind) >= 0 ? c.kind : "stat"
}

// approval cards at urgency 3 are high risk: red tint, every screen (docs/contract.md)
function highRisk(c) {
    return !!c && c.kind === "approval" && c.urgency >= 3
}

// "↑1.2 MB/s  ↓8.6 MB/s" -> { up: "1.2 MB/s", down: "8.6 MB/s" }, null when the value is not a speed pair
function speeds(v) {
    const m = /↑\s*([^↓]+?)\s*↓\s*(.+)$/.exec(v || "")
    return m ? { up: m[1].trim(), down: m[2].trim() } : null
}

// the glyph a card shows when its icon is not a picture
function glyph(c) {
    if (!c)
        return "sparkles"
    const t = template(c)
    if (t === "voice")
        return "audio-lines"
    if (t === "approval")
        return "shield"
    if (t === "media" && !/^(file|qrc|https?):/.test(c.icon || ""))
        return "list-music"
    return c.icon || "sparkles"
}

function mmss(ms) {
    if (!(ms >= 0))
        return "--:--"
    const s = Math.floor(ms / 1000)
    return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
}

// stable small number from a string (a still waveform shape per song)
function seed(s) {
    let h = 0
    for (let i = 0; i < (s || "").length; ++i)
        h = (h * 31 + s.charCodeAt(i)) % 997
    return h
}

function action(c, part) {
    const list = c && c.actions ? c.actions : []
    for (let i = 0; i < list.length; ++i)
        if (list[i].id.indexOf(part) >= 0)
            return list[i]
    return null
}
