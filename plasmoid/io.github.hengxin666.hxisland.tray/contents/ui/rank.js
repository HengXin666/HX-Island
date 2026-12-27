// Which tray items sit on the panel and in what order. Pure: entries [{ itemId, title, status, index }], usage { id: { score,
// last } } with last in ms, status as Plasma's ItemStatus (1 Passive, 2 Active, 3 NeedsAttention)
.pragma library

var PASSIVE = 1;
var ATTENTION = 3;
var HALF_LIFE_MS = 14 * 24 * 3600 * 1000;

// a use counts 1 now and half as much two weeks later
function score(u, now) {
    if (!u || !(u.score > 0))
        return 0;
    return u.score * Math.pow(0.5, Math.max(0, now - u.last) / HALF_LIFE_MS);
}

function bumped(u, now) {
    return { score: score(u, now) + 1, last: now };
}

function byTitle(a, b) {
    return String(a.title).localeCompare(String(b.title)) || a.index - b.index;
}

function pinsOf(shown, pinned) {
    const pins = [];
    for (const id of pinned) {
        const e = shown.find(x => x.itemId === id);
        if (e && pins.indexOf(e) < 0)
            pins.push(e);
    }
    return pins;
}

// the popup: pinned first in pin order, then by title, so a tile keeps its place however use changes
function order(entries, usage, now, pinned, hidden) {
    const shown = entries.filter(e => hidden.indexOf(e.itemId) < 0);
    const pins = pinsOf(shown, pinned);
    return pins.concat(shown.filter(e => pins.indexOf(e) < 0).sort(byTitle));
}

// the panel row: every pinned item, then the count most used non-passive ones, plus any other item asking for
// attention while it asks; those sit by title, so the row only changes when an item enters or leaves, never by
// reshuffling
function inline(entries, usage, now, pinned, hidden, count) {
    const shown = entries.filter(e => hidden.indexOf(e.itemId) < 0);
    const pins = pinsOf(shown, pinned);
    const rest = shown.filter(e => pins.indexOf(e) < 0 && e.status !== PASSIVE);
    rest.sort((a, b) => score(usage[b.itemId], now) - score(usage[a.itemId], now) || byTitle(a, b));
    const top = rest.slice(0, Math.max(0, count));
    const calling = rest.slice(top.length).filter(e => e.status === ATTENTION);
    return pins.concat(top.concat(calling).sort(byTitle));
}
