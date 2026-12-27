// How often each tray item was used, in one SQLite table that every instance of the widget in plasmashell shares
// (LocalStorage, under ~/.local/share/plasmashell/QML/OfflineStorage); listeners hear every bump
.pragma library
.import QtQuick.LocalStorage as Sql
.import "rank.js" as Rank

var cache = null;
var listeners = [];

function db() {
    return Sql.LocalStorage.openDatabaseSync("io.github.hengxin666.hxisland.tray", "", "HX Tray usage", 100000);
}

function all() {
    if (cache)
        return cache;
    cache = {};
    db().transaction(function (tx) {
        tx.executeSql("CREATE TABLE IF NOT EXISTS usage (id TEXT PRIMARY KEY, score REAL, last REAL)");
        const rows = tx.executeSql("SELECT id, score, last FROM usage").rows;
        for (let i = 0; i < rows.length; ++i)
            cache[rows.item(i).id] = { score: rows.item(i).score, last: rows.item(i).last };
    });
    return cache;
}

function bump(id) {
    if (!id)
        return;
    const u = Rank.bumped(all()[id], Date.now());
    cache[id] = u;
    db().transaction(function (tx) {
        tx.executeSql("INSERT OR REPLACE INTO usage (id, score, last) VALUES (?, ?, ?)", [id, u.score, u.last]);
    });
    for (const f of listeners.slice())
        f();
}

function listen(f) {
    listeners.push(f);
}

function unlisten(f) {
    const i = listeners.indexOf(f);
    if (i >= 0)
        listeners.splice(i, 1);
}
