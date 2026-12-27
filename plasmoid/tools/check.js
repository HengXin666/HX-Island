// Read-only Plasma shell script: for every panel with a system tray, the widget ids in order and where HX Tray is
var id = "io.github.hengxin666.hxisland.tray";
panels().forEach(function (p) {
    var trays = p.widgets("org.kde.plasma.systemtray");
    if (trays.length === 0)
        return;
    p.currentConfigGroup = ["General"];
    var ours = p.widgets(id);
    var order = String(p.readConfig("AppletOrder")).split(";");
    var mine = ours.length ? order.indexOf(String(ours[0].id)) : -1;
    var tray = order.indexOf(String(trays[0].id));
    print("panel " + p.id + " order " + order.join(";") + " | hx-tray " + (ours.length ? ours[0].id : "none") +
          (mine >= 0 && mine === tray - 1 ? " right before tray " : " NOT before tray ") + trays[0].id);
});
