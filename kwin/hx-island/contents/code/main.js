// Tells hx-island over D-Bus what only KWin can see on Wayland:
//   SetActiveOutput(name)        the output of the focused window (no window focused: KWin's active screen)
//   SetFullscreenOutputs(names)  the outputs whose topmost window is fullscreen, comma separated ("" for none), so
//                                the island hides there while a video (or anything) is fullscreen
const SERVICE = "org.hx.Island1";
const PATH = "/org/hx/Island1";
const IFACE = "org.hx.Island1";

let watched = null;
let lastSent = "";
let lastFullscreen = null;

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

// per output, the topmost shown normal window decides: fullscreen hides the island there
function fullscreenOutputs() {
    const order = workspace.stackingOrder;
    const decided = {};
    const out = [];
    for (let i = order.length - 1; i >= 0; --i) {
        const w = order[i];
        if (!w || w.deleted || !w.normalWindow || w.minimized || w.hidden || !w.output || !onCurrentDesk(w))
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

function changed() { reportFullscreen(false); }

function watch(w) {
    if (!w)
        return;
    w.fullScreenChanged.connect(changed);
    w.minimizedChanged.connect(changed);
    w.outputChanged.connect(changed);
}

function onActivated(w) {
    if (watched)
        watched.outputChanged.disconnect(report); // the focused window dragged to the other screen
    watched = w || null;
    if (watched)
        watched.outputChanged.connect(report);
    report();
    reportFullscreen(true); // also catches up an island that started after the last change
}

workspace.windowActivated.connect(onActivated);
workspace.windowAdded.connect(function (w) { watch(w); changed(); });
workspace.windowRemoved.connect(changed);
workspace.stackingOrderChanged.connect(changed);
workspace.currentDesktopChanged.connect(changed);
workspace.currentActivityChanged.connect(changed);
workspace.screensChanged.connect(function () { lastSent = ""; report(); reportFullscreen(true); });
workspace.windowList().forEach(watch);
onActivated(workspace.activeWindow);
