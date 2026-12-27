// Plasma shell script (qdbus6 org.kde.plasmashell /PlasmaShell evaluateScript): puts HX Tray right before the
// system tray on every panel that has one and no HX Tray yet; prints one line per panel. replace @HIDDEN@ with
// comma separated item ids for the new widgets' hidden list, or with nothing
var id = "io.github.hengxin666.hxisland.tray";
var hidden = "@HIDDEN@";
var out = [];
panels().forEach(function (p) {
    var trays = p.widgets("org.kde.plasma.systemtray");
    if (trays.length === 0)
        return;
    if (p.widgets(id).length > 0) {
        out.push("panel " + p.id + ": already has it");
        return;
    }
    // the panel inserts a widget dropped on the left half of the tray before it; drop points are in the panel
    // layout's coordinates, which start at the first widget, while geometry is in scene coordinates
    var vertical = p.formFactor === "vertical";
    var g = trays[0].geometry;
    var start = Infinity;
    p.widgets().forEach(function (w) { start = Math.min(start, vertical ? w.geometry.y : w.geometry.x); });
    var x = vertical ? g.width / 2 : Math.max(0, g.x - start + Math.min(4, g.width / 4));
    var y = vertical ? Math.max(0, g.y - start + Math.min(4, g.height / 4)) : g.height / 2;
    var w = p.addWidget(id, x, y, -1, -1);
    if (hidden !== "") {
        w.currentConfigGroup = ["General"];
        w.writeConfig("hidden", hidden.split(","));
        w.reloadConfig();
    }
    out.push("panel " + p.id + ": added widget " + w.id + " at tray " + trays[0].id);
});
print(out.join("\n"));
