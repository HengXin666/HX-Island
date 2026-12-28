// The KWin script (kwin/hx-island/contents/code/main.js) run in a QJSEngine against a fake KWin 6.8 workspace.
// The fake only has the signals KWin 6.8.4 really has (no workspace.stackingOrderChanged): KWin unloads a
// script whose top level throws, so the script must load and still report the focused and fullscreen outputs
#include <QFile>
#include <QJSEngine>
#include <QtTest>
#include <memory>

static const char *Harness = R"JS(
function Signal() { this.slots = []; }
Signal.prototype.connect = function (f) { this.slots.push(f); };
Signal.prototype.disconnect = function (f) { this.slots = this.slots.filter(function (s) { return s !== f; }); };
Signal.prototype.emit = function (a) { this.slots.slice().forEach(function (s) { s(a); }); };

var calls = [];
function callDBus(service, path, iface, method, arg) { calls.push(method + "=" + arg); }
function last(method) {
    for (var i = calls.length - 1; i >= 0; --i)
        if (calls[i].indexOf(method + "=") === 0)
            return calls[i].substring(method.length + 1);
    return null;
}

var DP = { name: "DP-1" }, HDMI = { name: "HDMI-A-1" };
var desk = { id: "d1" };
var nextPid = 100;
function makeWindow(output, app) {
    return { output: output, pid: nextPid++, desktopFileName: app || "", resourceClass: app || "",
             frameGeometry: { x: 0, y: 0, width: 800, height: 600 }, normalWindow: true, desktopWindow: false, deleted: false, minimized: false, hidden: false,
             fullScreen: false, onAllDesktops: false, desktops: [desk], activities: [],
             fullScreenChanged: new Signal(), minimizedChanged: new Signal(), outputChanged: new Signal(),
             frameGeometryChanged: new Signal(), desktopsChanged: new Signal() };
}

var KWin = { MaximizeArea: 2 };
var a = makeWindow(DP, "mpv"), b = makeWindow(HDMI, "org.kde.dolphin");
var workspace = {
    clientArea: function (kind, w) { return { x: 0, y: 0, width: 1920, height: 1040 }; },
    activeWindow: a, activeScreen: DP, currentDesktop: desk, currentActivity: "act",
    stackingOrder: [b, a],
    windowList: function () { return this.stackingOrder.slice(); },
    windowActivated: new Signal(), windowAdded: new Signal(), windowRemoved: new Signal(),
    currentDesktopChanged: new Signal(), currentActivityChanged: new Signal(), screensChanged: new Signal()
};
function activate(w) {
    workspace.stackingOrder = workspace.stackingOrder.filter(function (x) { return x !== w; }).concat([w]);
    workspace.activeWindow = w;
    workspace.windowActivated.emit(w);
}
)JS";

class TstKwinScript : public QObject
{
    Q_OBJECT

    std::unique_ptr<QJSEngine> engine;

    QString eval(const QString &code)
    {
        const QJSValue v = engine->evaluate(code);
        if (v.isError())
            return QStringLiteral("ERROR ") + v.toString();
        return v.toString();
    }

private slots:
    void init()
    {
        engine = std::make_unique<QJSEngine>(); // a fresh one per test: main.js declares top-level consts
        QCOMPARE(eval(QString::fromUtf8(Harness)).startsWith(QStringLiteral("ERROR")), false);
        QFile f(QStringLiteral(ISLAND_KWIN_SCRIPT));
        QVERIFY(f.open(QIODevice::ReadOnly));
        // KWin wraps the script the same way: an exception at the top level unloads it
        const QJSValue r = engine->evaluate(QString::fromUtf8(f.readAll()), f.fileName());
        QVERIFY2(!r.isError(), qPrintable(r.toString() + QStringLiteral(" line ") + r.property(QStringLiteral("lineNumber")).toString()));
    }

    void loadReportsFocusedAndNoFullscreen()
    {
        QCOMPARE(eval(QStringLiteral("last('SetActiveOutput')")), QStringLiteral("DP-1"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QString());
    }

    void fullscreenWindowReported()
    {
        eval(QStringLiteral("a.fullScreen = true; a.fullScreenChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QStringLiteral("DP-1"));
        eval(QStringLiteral("a.fullScreen = false; a.fullScreenChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QString());
    }

    void newFullscreenWindowOnOtherScreen()
    {
        eval(QStringLiteral("var c = makeWindow(HDMI); c.fullScreen = true; workspace.stackingOrder.push(c);"
                            "workspace.windowAdded.emit(c)"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QStringLiteral("HDMI-A-1"));
        eval(QStringLiteral("workspace.stackingOrder.pop(); workspace.windowRemoved.emit(c)"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QString());
    }

    // a window raised over the fullscreen one on the same screen shows the island there again
    void raisedWindowCoversFullscreen()
    {
        eval(QStringLiteral("b.fullScreen = true; b.fullScreenChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QStringLiteral("HDMI-A-1"));
        eval(QStringLiteral("var d = makeWindow(HDMI); workspace.stackingOrder.push(d); workspace.windowAdded.emit(d); activate(d)"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QString());
        QCOMPARE(eval(QStringLiteral("last('SetActiveOutput')")), QStringLiteral("HDMI-A-1"));
    }

    // the windows in front: the focused one, and the topmost one on the focused screen when it fills it
    void frontApps()
    {
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")), QStringLiteral(R"([{"pid":100,"app":"mpv","cls":"mpv"}])"));
        // a small focused window over a maximised player: both are in front
        eval(QStringLiteral("var e = makeWindow(DP, 'konsole'); workspace.stackingOrder.push(e); workspace.windowAdded.emit(e);"
                            "a.frameGeometry = { x: 0, y: 0, width: 1920, height: 1040 }; a.frameGeometryChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")), QStringLiteral(R"([{"pid":100,"app":"mpv","cls":"mpv"}])"));
        eval(QStringLiteral("activate(e)"));
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")), QStringLiteral(R"([{"pid":102,"app":"konsole","cls":"konsole"}])"));
        // the player raised and maximised behind a focused dialog on the same screen: the topmost one decides
        eval(QStringLiteral("workspace.stackingOrder = [b, e, a]; e.frameGeometryChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")),
                 QStringLiteral(R"([{"pid":102,"app":"konsole","cls":"konsole"},{"pid":100,"app":"mpv","cls":"mpv"}])"));
        // minimised: no longer in front
        eval(QStringLiteral("a.minimized = true; a.minimizedChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")), QStringLiteral(R"([{"pid":102,"app":"konsole","cls":"konsole"}])"));
        // another virtual desktop: nothing of this one is in front
        eval(QStringLiteral("workspace.currentDesktop = { id: 'd2' }; workspace.currentDesktopChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")), QStringLiteral("[]"));
    }

    // KWin 6.8 lists the island's own layer-shell surface as a normal window, on all desktops and above every app
    // (it skips the taskbar): it must not decide what is in front, or a fullscreen window never hides the island
    void islandSurfaceAboveFullscreen()
    {
        eval(QStringLiteral("var isl = makeWindow(DP, 'hx-island'); isl.skipTaskbar = true; isl.onAllDesktops = true;"
                            "isl.desktops = []; isl.frameGeometry = { x: 720, y: 0, width: 480, height: 68 };"
                            "workspace.stackingOrder.push(isl); workspace.windowAdded.emit(isl)"));
        eval(QStringLiteral("a.fullScreen = true; a.fullScreenChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QStringLiteral("DP-1"));
        // the player maximised above a focused dialog: still in front with the island on top of both
        eval(QStringLiteral("var e = makeWindow(DP, 'konsole'); workspace.stackingOrder = [b, e, a, isl]; workspace.activeWindow = e;"
                            "workspace.windowActivated.emit(e); a.fullScreen = false;"
                            "a.frameGeometry = { x: 0, y: 0, width: 1920, height: 1040 }; a.fullScreenChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetFullscreenOutputs')")), QString());
        QCOMPARE(eval(QStringLiteral("last('SetFrontApps')")),
                 QStringLiteral(R"([{"pid":103,"app":"konsole","cls":"konsole"},{"pid":100,"app":"mpv","cls":"mpv"}])"));
    }

    void focusedWindowMovedToOtherScreen()
    {
        eval(QStringLiteral("activate(a); a.output = HDMI; a.outputChanged.emit()"));
        QCOMPARE(eval(QStringLiteral("last('SetActiveOutput')")), QStringLiteral("HDMI-A-1"));
    }

};

QTEST_GUILESS_MAIN(TstKwinScript)
#include "tst_kwin_script.moc"
