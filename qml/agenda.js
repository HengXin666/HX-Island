// agenda.js: the agenda pages' small sums (AgendaPage, FocusPage, FocusPill): the focus countdown and what the
// next item's chip says. Times come from the card (agenda_cards.cpp); fixtures give leftSec / inMin instead.
.pragma library

// ms left in the focus run: from endsAt against the page's clock, else the fixture's leftSec
function leftMs(run, clock) {
    if (!run)
        return 0
    if (run.endsAt > 0)
        return Math.max(0, run.endsAt - clock)
    return Math.max(0, (run.leftSec || 0) * 1000)
}

// 754000 -> "12:34", 3723000 -> "1:02:03"
function mmss(ms) {
    const s = Math.ceil(Math.max(0, ms) / 1000)
    const h = Math.floor(s / 3600), m = Math.floor(s % 3600 / 60), r = s % 60
    const two = n => (n < 10 ? "0" : "") + n
    return h > 0 ? h + ":" + two(m) + ":" + two(r) : two(m) + ":" + two(r)
}

// minutes until a row starts, -1 when unknown or started
function minutesTo(row, clock) {
    if (!row)
        return -1
    if (row.startAt > 0)
        return row.startAt > clock ? Math.ceil((row.startAt - clock) / 60000) : -1
    return row.inMin >= 0 ? row.inMin : -1
}

// the hero row's chip: 进行中 / 12 分钟后 / 2 小时后 / 下一项
function chip(row, clock) {
    if (!row)
        return ""
    if (row.state === "now")
        return row.end ? "进行中 · 到 " + row.end : "进行中"
    if (row.time === "全天")
        return "全天"
    const m = minutesTo(row, clock)
    if (m >= 0 && m < 60)
        return m + " 分钟后"
    if (m >= 60 && m < 12 * 60)
        return Math.floor(m / 60) + " 小时后"
    return "下一项"
}

// a meeting's join is the one action that says yes from 15 minutes before
function joinSoon(row, clock) {
    if (!row)
        return false
    const m = minutesTo(row, clock)
    return row.state === "now" || (m >= 0 && m <= 15)
}

// the row's glyph: a meeting, a todo (ticked or not), the focus run
function rowGlyph(row) {
    if (!row)
        return "calendar"
    if (row.kind === "todo")
        return row.done ? "circle-check" : "square"
    return row.kind === "focus" ? "timer" : "calendar"
}
