// Pushes the output of the focused window to hx-island over D-Bus (org.hx.Island1.SetActiveOutput); only KWin can
// see other windows on Wayland. No window focused (desktop clicked): KWin's active screen.
const SERVICE = "org.hx.Island1";
const PATH = "/org/hx/Island1";
const IFACE = "org.hx.Island1";

let watched = null;
let lastSent = "";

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

function onActivated(w) {
    if (watched)
        watched.outputChanged.disconnect(report); // the focused window dragged to the other screen
    watched = w || null;
    if (watched)
        watched.outputChanged.connect(report);
    report();
}

workspace.windowActivated.connect(onActivated);
workspace.screensChanged.connect(function () { lastSent = ""; report(); });
onActivated(workspace.activeWindow);
