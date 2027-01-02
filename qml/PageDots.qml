// PageDots: 岛仔's page dots at the bottom of the expanded island, one per page of the page ring and in its order
// (island.js pageRing: the same list the pager, the ‹ › arrows and the wheel walk, so dot i IS page i). The shown
// page's dot springs 4 -> 16 wide and white (daozai src/app.rs:1403 Spring 380 / 0.86, 2913 dots_target, 6246-6330
// layout). A click on a dot opens its page.
// Under the pointer the row opens (spring) into a dock of the pages' own icons (island.js pageFace: the registry's
// icon) with a fisheye, scale = 1 + A·exp(-(dx/σ)²) around the cursor, and the name of the page under the cursor
// above it; leaving folds it back into dots. With 悬停切换页面 on, resting 0.2 s on an icon opens its page
// (daozai src/hover_navigation.rs, a still cursor never switches twice).
//   PageDots { anchors.fill: parent; pages: [{ id, name, icon }]; current: 2; hoverSwitch: false
//              onRequested: id => ... }
// The item spans the island; the dot row sits at height - 7.2.
import QtQuick
import HxUi

import "dzdots.js" as D
import "dzanim.js" as A

Item {
    id: root
    objectName: "pageDots"
    property var pages: []        // [{ id, name, icon }] the page ring, in order
    // the delegates are rebuilt only when a page, its name or its icon changes, not on every card update
    property var entries: []
    onPagesChanged: {
        const sig = JSON.stringify(pages)
        if (sig !== sigSeen) { sigSeen = sig; entries = pages }
    }
    property string sigSeen: ""
    property int current: 0       // the ring index shown
    property bool hoverSwitch: false
    signal requested(string id)

    readonly property int count: entries.length
    readonly property real cy: height - D.DOT_Y
    readonly property bool reduced: Theme.reducedMotion

    // ---- springs: one dot width per page (by id, so a page list change keeps each page's own dot), the dock's open
    property var springs: ({})
    // 岛仔's Spring (qml/dzanim.js = daozai src/anim.rs), k 380 ζ 0.86 for every dot (daozai src/app.rs:1403)
    function spring(v, k, zeta) { return { pos: v, vel: 0, target: v, k: k, c: A.damping(k, zeta) } }
    function snap(s, v) { s.pos = v; s.target = v; s.vel = 0; return s }
    property var dock: spring(0, D.DOCK_K, D.DOCK_ZETA)
    // the fisheye's centre follows the pointer on the same spring, so the magnification glides at the display's
    // refresh rate (FrameAnimation) instead of jumping with each pointer event
    property var focusX: spring(-1, D.DOCK_K, D.DOCK_ZETA)
    property int tick: 0 // bumped every frame the springs move: the bindings below re-read them
    property real last: 0
    function retarget() {
        const next = {}
        for (let i = 0; i < entries.length; ++i) {
            const id = entries[i].id, t = D.dotTarget(i, current)
            const s = springs[id] || spring(t, D.DOT_K, D.DOT_ZETA) // a new page's dot appears settled
            s.target = t
            if (reduced) snap(s, t)
            next[id] = s
        }
        springs = next
        dock.target = hovered ? 1 : 0
        if (reduced) snap(dock, dock.target)
        tick++
        frames.running = true
    }
    onEntriesChanged: retarget()
    onCurrentChanged: retarget()
    // island-shots / the frame test hold the dock open at a cursor x (no pointer offscreen); -1 = the real pointer
    property real shotCursorX: -1
    readonly property bool hovered: hover.hovered || shotCursorX >= 0
    onHoveredChanged: {
        retarget()
        if (!hovered) { snap(focusX, -1); dwellTimer.stop(); root.st = ({ pending: null, since: 0, selX: null, selY: null }) }
    }
    Component.onCompleted: retarget()
    FrameAnimation {
        id: frames
        onTriggered: {
            const dt = frameTime > 0 ? frameTime : 1 / 60
            let moving = false
            for (const id in root.springs) {
                const s = root.springs[id]
                A.step(s, dt)
                if (A.settled(s.pos, s.vel, s.target, 16)) root.snap(s, s.target); else moving = true
            }
            A.step(root.dock, dt)
            A.step(root.focusX, dt)
            if (A.settled(root.focusX.pos, root.focusX.vel, root.focusX.target, 24)) root.snap(root.focusX, root.focusX.target); else moving = true
            if (A.settled(root.dock.pos, root.dock.vel, root.dock.target, 1)) root.snap(root.dock, root.dock.target); else moving = true
            root.tick++
            if (!moving) running = false
        }
    }

    // ---- geometry, re-read each frame
    readonly property var widths: { tick; return entries.map(e => springs[e.id] ? springs[e.id].pos : D.DOT_W) }
    readonly property var dots: D.dotsLayout(widths, width)
    readonly property real e: { tick; return Math.max(0, Math.min(1.08, dock.pos)) } // 0 dots … 1 dock (a little overshoot)
    property real pointerX: -1
    readonly property real cursorX: shotCursorX >= 0 ? shotCursorX : pointerX
    onCursorXChanged: {
        if (cursorX < 0) return
        if (focusX.pos < 0 || reduced) snap(focusX, cursorX) // entering: the fisheye starts under the pointer
        else focusX.target = cursorX
        frames.running = true
    }
    readonly property real fx: { tick; return focusX.pos }
    readonly property var dockL: D.dockLayout(count, width, hovered && cursorX >= 0 && fx >= 0 ? fx : null)
    // HiDPI: a resting icon's centre sits on a device pixel (the owner's scales 1.5 / 1.7)
    function px(v) { const r = Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1; return Math.round(v * r) / r }
    readonly property int under: hovered && cursorX >= 0 ? D.dockHitAt(dockL, cursorX) : -1 // as drawn, magnified

    // what the pointer may touch: the dot row (岛仔's 12 px tall hit band), grown to the dock while open
    readonly property real restW: count * D.DOCK_SLOT
    Item {
        id: zone
        readonly property real w: Math.max(root.dots.total + 16, root.e > 0.02 || root.hovered ? root.restW + 24 : 0)
        x: (root.width - w) / 2
        width: w
        y: root.cy - (root.hovered ? 40 : 6)
        height: root.hovered ? 48 : 12
        HoverHandler {
            id: hover
            cursorShape: Qt.PointingHandCursor
            onPointChanged: {
                root.pointerX = point.position.x + zone.x
                if (root.hoverSwitch) root.dwellAt(point.position.x + zone.x, point.position.y + zone.y)
            }
        }
        TapHandler {
            onTapped: (ev) => {
                const x = ev.position.x + zone.x
                const i = root.e > 0.5 ? D.dockHitAt(D.dockLayout(root.count, root.width, x), x) : D.dotHit(root.dots, x)
                if (i >= 0) root.requested(root.entries[i].id)
            }
        }
    }

    // 悬停切换页面: rest 0.2 s on an icon (daozai src/hover_navigation.rs)
    property var st: ({ pending: null, since: 0, selX: null, selY: null })
    function dwellAt(x, y) {
        const i = D.dockHitAt(D.dockLayout(count, width, x), x)
        const r = D.dwell(st, i >= 0 && i !== current ? entries[i].id : null, x, y, Date.now() / 1000)
        if (r.fire !== null) { dwellTimer.stop(); requested(r.fire) }
        else if (r.wait !== null) { dwellTimer.interval = Math.max(1, r.wait * 1000); dwellTimer.x = x; dwellTimer.y = y; dwellTimer.restart() }
        else dwellTimer.stop()
    }
    Timer { id: dwellTimer; property real x; property real y; onTriggered: if (root.hovered) root.dwellAt(x, y) }

    // ---- the dock's plate: fades in behind the icons as the row opens
    Rectangle {
        opacity: Math.min(1, root.e)
        visible: opacity > 0.01
        readonly property real w: root.dots.total + (root.dockL.total + 12 - root.dots.total) * root.e
        x: (root.width - w) / 2
        width: w
        height: 4 + (30 - 4) * root.e
        y: root.cy + 2 + 3 * Math.min(1, root.e) - height // open: its foot 5 px above the island's edge
        radius: Math.min(height / 2, 9)
        color: Qt.rgba(28 / 255, 28 / 255, 30 / 255, 0.96)
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.06)
    }

    Repeater {
        model: root.entries.map(p => p.id) // modelData: the page id (tests/tst_tab_sync reads it with `current`)
        Item {
            id: cell
            objectName: "pageDot"
            required property string modelData
            required property int index
            readonly property var face: root.entries[index] || ({ id: modelData, name: "", icon: "" })
            readonly property bool current: index === root.current
            readonly property real dotX: root.dots.x[index] !== undefined ? root.dots.x[index] : 0
            readonly property real dotW: root.dots.w[index] !== undefined ? root.dots.w[index] : D.DOT_W
            readonly property real k: root.dockL.k[index] !== undefined ? root.dockL.k[index] : 1
            readonly property real dockC: root.dockL.c[index] !== undefined ? root.dockL.c[index] : 0
            readonly property real centre: dotX + dotW / 2 + (dockC - dotX - dotW / 2) * Math.min(1, root.e)
            readonly property real on: D.dotOn(dotW)
            readonly property bool under: index === root.under
            // the icon's centre: on the row while folded, then its foot 1 px above the dot line, growing upwards
            readonly property real iconY: root.cy - (1 + 9 * cell.k) * Math.min(1, root.e)

            Rectangle { // the dot (daozai src/app.rs:6320-6336)
                readonly property real fade: Math.max(0, 1 - root.e * 2)
                visible: fade > 0.01
                opacity: fade
                x: cell.centre - width / 2; y: root.cy - D.DOT_H / 2
                width: cell.dotW; height: D.DOT_H; radius: D.DOT_H / 2
                color: Qt.rgba((92 + (255 - 92) * cell.on) / 255, (92 + (255 - 92) * cell.on) / 255, (96 + (255 - 96) * cell.on) / 255, 1)
                Rectangle { // hover halo on a page not shown
                    visible: cell.under && !cell.current
                    x: -1; y: -1; width: parent.width + 2; height: parent.height + 2; radius: 3
                    color: Qt.rgba(1, 1, 1, D.DOT_HOVER_A / 255)
                }
            }
            // 岛仔's hover tween (egui animate_bool, 0.1 s), at the display's refresh rate
            property real hoverT: under && !current ? 1 : 0
            Behavior on hoverT { enabled: !root.reduced; NumberAnimation { duration: 100 } }
            Rectangle { // the block behind an icon (daozai src/app.rs:6296 21×18 r5): the shown page's in 岛仔's GRAY
                // α .30, a hovered one's white α hover·25 (daozai src/app.rs:6277-6283)
                visible: (cell.current || cell.hoverT > 0.01) && root.e > 0.01
                opacity: Math.min(1, root.e)
                width: 21 * cell.k; height: 18 * cell.k; radius: 5 * cell.k
                x: root.px(cell.centre) - width / 2; y: root.px(cell.iconY) - height / 2
                color: cell.current ? Qt.rgba(D.DOCK_GRAY[0] / 255, D.DOCK_GRAY[1] / 255, D.DOCK_GRAY[2] / 255, 0.30)
                                    : Qt.rgba(1, 1, 1, cell.hoverT * 25 / 255)
            }
            PageGlyph { // a vector Shape (qml/PageGlyph.qml): the fisheye scale stays sharp at any size
                id: glyph
                visible: root.e > 0.01
                opacity: Math.min(1, root.e * 1.5)
                icon: cell.face.icon
                size: D.DOCK_ICON
                // daozai src/app.rs:6275-6283: the shown page mix(GRAY, white, .45), the rest gray 174 → white on hover
                color: cell.current ? Qt.rgba(D.DOCK_INK_ON[0] / 255, D.DOCK_INK_ON[1] / 255, D.DOCK_INK_ON[2] / 255, 1)
                                    : Qt.rgba((174 + 81 * cell.hoverT) / 255, (174 + 81 * cell.hoverT) / 255, (174 + 81 * cell.hoverT) / 255, 1)
                scale: cell.k * Math.min(1, root.e)
                x: root.px(cell.centre) - width / 2
                y: root.px(cell.iconY) - height / 2 // grows upwards, its foot on the plate
            }
            Rectangle { // the name of the page under the cursor, above its icon
                visible: cell.under && root.e > 0.3 && cell.face.name !== ""
                opacity: Math.min(1, (root.e - 0.3) / 0.5)
                width: Math.min(120, label.implicitWidth + 12); height: 18; radius: 6
                x: Math.max(4, Math.min(root.width - width - 4, cell.centre - width / 2))
                y: cell.iconY - 9 * cell.k - 5 - height
                color: Qt.rgba(12 / 255, 12 / 255, 14 / 255, 0.94)
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.10)
                Text {
                    id: label
                    anchors.centerIn: parent
                    width: parent.width - 12
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    text: cell.face.name
                    color: "#ffffff"
                    font.pixelSize: 11
                }
            }
        }
    }
}
