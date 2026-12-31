// FocusPage: 岛仔's 番茄专注 page 1:1 (daozai src/pages.rs page_focus): on the left a 7-wide gradient ring
// (RED_TOP -> RED, green while resting) on a dark track with a soft glow and the stopwatch in it; on the right the
// big mm:ss (HERO+1 bold) with the phase under it (专注时间 / 休息) and the round reset button; under those the
// 专注 / ▶ / 休息 capsules. Our run comes from agenda/focus (card.detail); the buttons send the card's actions.
//   FocusPage { card: activity; hub: Hub }
import QtQuick
import HxUi

import "island.js" as Island
import "agenda.js" as Agenda

Item {
    id: root
    objectName: "focusPage"
    property var card
    property QtObject hub
    // page contract (ROUTE.md): the top bar draws the title and the header buttons
    readonly property string pageTitle: "番茄"
    readonly property string pageTitleAccent: "专注"
    readonly property color pageTitleAccentColor: rED_TOP
    readonly property var headerActions: [{ id: "settings", label: "设置" }]

    readonly property color rED: Qt.rgb(242/255, 48/255, 70/255)        // daozai src/theme.rs:13 RED
    readonly property color rED_TOP: Qt.rgb(253/255, 104/255, 92/255)   // daozai src/theme.rs:14 RED_TOP
    readonly property color sOFT_GREEN: Qt.rgb(118/255, 196/255, 151/255) // daozai src/theme.rs:21 SOFT_GREEN
    readonly property color gRAY: Qt.rgb(178/255, 178/255, 186/255)     // daozai src/theme.rs:27 GRAY
    readonly property color bTN: Qt.rgb(40/255, 40/255, 43/255)         // daozai src/theme.rs:29 BTN
    readonly property real hERO: 29                                     // daozai src/theme.rs:66 size::HERO
    readonly property real bODY: 11.5                                   // daozai src/theme.rs:67 size::BODY
    readonly property real sMALL: 11                                    // daozai src/theme.rs:68 size::SMALL
    readonly property real rx: 79; readonly property real ry: 74; readonly property real rr: 32 // daozai src/pages.rs:420

    readonly property real ox: 0
    readonly property real oy: 0
    readonly property real u: width / 419
    function X(v) { return (v - ox) * u }
    function Y(v) { return (v - oy) * u }
    function S(v) { return v * u }

    readonly property var run: (card && card.detail) || ({})
    readonly property bool resting: run.phase === "break"
    readonly property color top: resting ? sOFT_GREEN : rED_TOP
    readonly property color bottom: resting ? Qt.darker(sOFT_GREEN, 1.25) : rED
    readonly property real leftMs: Agenda.leftMs(run, clock)
    readonly property real total: (run.totalMin || 0) * 60000
    readonly property real progress: total > 0 ? 1 - leftMs / total : (card ? card.progress : 0)
    property real clock: Date.now()

    implicitWidth: 419
    implicitHeight: 140 * u

    function act(id) { if (root.hub && id) root.hub.activate(root.card.id, id) }
    function hasAction(id) { return (root.card.actions || []).some(a => a.id === id) }

    Timer { interval: 1000; repeat: true; running: root.visible && root.run.endsAt > 0; onTriggered: root.clock = Date.now() }

    Rectangle { // glow, r 48 (pages.rs:430)
        x: root.X(root.rx - 44); y: root.Y(root.ry - 44); width: root.u * 88; height: width; radius: width / 2
        color: Qt.rgba(root.bottom.r, root.bottom.g, root.bottom.b, 0.22)
    }
    Canvas {
        id: ring
        objectName: "focusRing"
        x: root.X(root.rx - root.rr - 4); y: root.Y(root.ry - root.rr - 4)
        width: root.u * (2 * root.rr + 8); height: width
        readonly property real p: Math.max(0, Math.min(1, root.progress))
        onPChanged: requestPaint()
        onWidthChanged: requestPaint()
        Connections { target: root; function onRestingChanged() { ring.requestPaint() } }
        onPaint: {
            const g = getContext("2d"); g.reset()
            const k = root.u, c = width / 2, r = root.rr * k
            g.lineWidth = 7 * k
            g.strokeStyle = root.resting ? Qt.rgba(root.top.r * 0.18, root.top.g * 0.18, root.top.b * 0.18, 1) : Qt.rgb(58/255, 22/255, 26/255)
            g.beginPath(); g.arc(c, c, r, 0, Math.PI * 2); g.stroke()
            if (p > 0.001) {
                const grad = g.createLinearGradient(0, c - r, 0, c + r)
                grad.addColorStop(0, root.top); grad.addColorStop(1, root.bottom)
                g.strokeStyle = grad; g.lineCap = "round"
                g.beginPath(); g.arc(c, c, r, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * p); g.stroke()
            }
        }
    }
    Icon { // stopwatch 15.5 (pages.rs:451)
        x: root.X(root.rx) - width / 2; y: root.Y(root.ry + 0.5) - height / 2
        name: root.resting ? "coffee" : "timer"
        size: root.u * 34
        color: "#ffffff"
    }
    Text { // 25:00 (pages.rs:455)
        objectName: "focusCountdown"
        x: root.X(264) - width / 2; y: root.Y(61) - height / 2
        text: Agenda.mmss(root.leftMs)
        color: root.resting ? root.sOFT_GREEN : "#ffffff"
        font.pixelSize: root.S(root.hERO + 1); font.weight: Font.Bold; font.features: { "tnum": 1 }
    }
    Text { // 专注时间 (pages.rs:456)
        x: root.X(264) - width / 2; y: root.Y(81) - height / 2
        text: root.resting ? "休息" : "专注时间"
        color: root.gRAY; font.pixelSize: root.S(root.sMALL)
    }
    Rectangle { // reset, r 11 at (329,50) (pages.rs:462)
        x: root.X(318); y: root.Y(39); width: root.u * 22; height: width; radius: width / 2
        color: Qt.rgb(28/255, 28/255, 30/255)
        Icon { anchors.centerIn: parent; name: "rotate-ccw"; size: root.u * 13; color: Qt.rgb(230/255, 230/255, 230/255) }
        TapHandler { onTapped: root.act("focus-stop") }
    }
    Repeater { // 专注 148..236, 休息 292..380, y 94 h 25 (pages.rs:474)
        model: [{ x: 148, label: "专注", rest: false }, { x: 292, label: "休息", rest: true }]
        Rectangle {
            required property var modelData
            readonly property bool selected: modelData.rest === root.resting
            readonly property color acc: modelData.rest ? root.sOFT_GREEN : root.rED_TOP
            x: root.X(modelData.x); y: root.Y(94); width: root.u * 88; height: root.u * 25; radius: height / 2
            color: selected ? Qt.tint(root.bTN, Qt.rgba(acc.r, acc.g, acc.b, 0.22)) : root.bTN
            Text {
                anchors.centerIn: parent
                text: parent.modelData.label
                color: parent.selected ? Qt.tint(parent.acc, Qt.rgba(1, 1, 1, 0.5)) : "#ffffff"
                font.pixelSize: root.S(root.bODY); font.weight: Font.DemiBold
            }
        }
    }
    Rectangle { // ▶ capsule 246..282 (pages.rs:488)
        x: root.X(246); y: root.Y(94); width: root.u * 36; height: root.u * 25; radius: height / 2
        color: root.rED
        Icon { anchors.centerIn: parent; name: root.run.phase === "work" || root.resting ? "pause" : "play"; size: root.u * 13; color: "#ffffff" }
        TapHandler { onTapped: root.act(root.hasAction("focus-start") ? "focus-start" : "focus-stop") }
    }
}
