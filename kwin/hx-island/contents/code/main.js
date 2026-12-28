// Tells hx-island over D-Bus what only KWin can see on Wayland:
//   SetActiveOutput(name)        the output of the focused window (no window focused: KWin's active screen)
//   SetFullscreenOutputs(names)  the outputs whose topmost window is fullscreen, comma separated ("" for none), so
//                                the island hides there while a video (or anything) is fullscreen
//   SetFrontApps(json)           the windows the user is looking at, [{ pid, app, cls }]: the focused one, and the
//                                topmost one on the focused screen when it is fullscreen or maximised. The island
//                                does not pop up an activity of these apps (a video playing in the player in front)
const SERVICE = "org.hx.Island1";
const PATH = "/org/hx/Island1";
const IFACE = "org.hx.Island1";

let watched = null;
let lastSent = "";
let lastFullscreen = null;
let lastFront = null;

function outputName() {
    const w = workspace.activeWindow;
    const out = w && !w.desktopWindow && !w.deleted && w.output ? w.output : workspace.activeScreen;
    return out ? String(out.name || "") : "";
}

function report() {
    const name = outputName();
    if (name === "" || name === lastSent)
        return;
    lastSent = name;
    callDBus(SERVICE, PATH, IFACE, "SetActiveOutput", name);
}

function onCurrentDesk(w) {
    const desk = w.onAllDesktops || w.desktops.indexOf(workspace.currentDesktop) >= 0;
    const acts = w.activities.length === 0 || w.activities.indexOf(workspace.currentActivity) >= 0;
    return desk && acts;
}

// an application window. KWin 6.8 also counts layer-shell surfaces (the island itself, on top of everything) as
// normal windows; they skip the taskbar, so they never decide what is in front
function appWindow(w) {
    return !!w && !!w.normalWindow && (!w.skipTaskbar || !!w.fullScreen);
}

// per output, the topmost shown application window decides: fullscreen hides the island there
function fullscreenOutputs() {
    const order = workspace.stackingOrder || workspace.windowList();
    const decided = {};
    const out = [];
    for (let i = order.length - 1; i >= 0; --i) {
        const w = order[i];
        if (!appWindow(w) || w.deleted || w.minimized || w.hidden || !w.output || !onCurrentDesk(w))
            continue;
        const name = String(w.output.name || "");
        if (name === "" || decided[name])
            continue;
        decided[name] = true;
        if (w.fullScreen)
            out.push(name);
    }
    return out.sort().join(",");
}

function reportFullscreen(force) {
    const names = fullscreenOutputs();
    if (!force && names === lastFullscreen)
        return;
    lastFullscreen = names;
    callDBus(SERVICE, PATH, IFACE, "SetFullscreenOutputs", names);
}

function shown(w) {
    return w && !w.deleted && !w.minimized && !w.hidden && onCurrentDesk(w);
}

function fills(w) {
    if (w.fullScreen)
        return true;
    if (typeof workspace.clientArea !== "function" || typeof KWin === "undefined" || KWin.MaximizeArea === undefined)
        return false;
    const area = workspace.clientArea(KWin.MaximizeArea, w);
    const g = w.frameGeometry;
    return !!area && !!g && g.width >= area.width && g.height >= area.height;
}

function frontApps() {
    const list = [];
    const add = function (w) {
        if (!shown(w) || list.some(function (x) { return x.w === w; }))
            return;
        list.push({ w: w, pid: Number(w.pid || 0), app: String(w.desktopFileName || ""), cls: String(w.resourceClass || "") });
    };
    const active = workspace.activeWindow;
    if (active && !active.desktopWindow)
        add(active);
    const screen = outputName();
    const order = workspace.stackingOrder || workspace.windowList();
    for (let i = order.length - 1; i >= 0; --i) {
        const w = order[i];
        if (!appWindow(w) || !shown(w) || !w.output || String(w.output.name || "") !== screen)
            continue;
        if (fills(w))
            add(w);
        break; // only the topmost window on that screen counts
    }
    return JSON.stringify(list.map(function (x) { return { pid: x.pid, app: x.app, cls: x.cls }; }));
}

function reportFront(force) {
    const json = frontApps();
    if (!force && json === lastFront)
        return;
    lastFront = json;
    callDBus(SERVICE, PATH, IFACE, "SetFrontApps", json);
}

function changed() { reportFullscreen(false); reportFront(false); }

// KWin unloads the whole script when its top level throws, and signals differ between KWin releases
// (6.8 has no workspace.stackingOrderChanged), so only connect the ones this KWin has
function on(obj, sig, fn) {
    if (obj && obj[sig] && typeof obj[sig].connect === "function")
        obj[sig].connect(fn);
}

function off(obj, sig, fn) {
    if (obj && obj[sig] && typeof obj[sig].disconnect === "function")
        obj[sig].disconnect(fn);
}

// raising a window comes with its activation; the rest of what changes the topmost window per screen is here
function watch(w) {
    if (!w)
        return;
    ["fullScreenChanged", "minimizedChanged", "outputChanged", "frameGeometryChanged", "desktopsChanged"]
        .forEach(function (sig) { on(w, sig, changed); });
}

function onActivated(w) {
    off(watched, "outputChanged", report); // the focused window dragged to the other screen
    watched = w || null;
    on(watched, "outputChanged", report);
    report();
    reportFullscreen(true); // also catches up an island that started after the last change
    reportFront(true);
}

on(workspace, "windowActivated", onActivated);
on(workspace, "windowAdded", function (w) { watch(w); changed(); });
on(workspace, "windowRemoved", changed);
on(workspace, "stackingOrderChanged", changed);
on(workspace, "currentDesktopChanged", changed);
on(workspace, "currentActivityChanged", changed);
on(workspace, "screensChanged", function () { lastSent = ""; report(); reportFullscreen(true); reportFront(true); });
workspace.windowList().forEach(watch);
onActivated(workspace.activeWindow);
