// IslandSurface: the island on one screen, one black shape (HxUi IslandShape) in four states:
//   idle      a small black pill (pinned tray icons in it, if any), or nothing ([island] alwaysShowPill=false)
//   compact   the top live activity (urgency >= 1): leading art / glyph + trailing live part; a second live activity
//             splits off as a small black bubble beside it
//   expanded  hover 300 ms or click: 420 px wide, one activity at a time, glyph row + dots, the tray drawer
//   focus     an interrupt (urgency 3, every screen: the water reminder, a high-risk approval) or an approval
//             (urgency >= 2): expanded on that card alone until it is answered
// Only the shape and its content move, nothing animates while idle.
//   IslandSurface { hub: Hub; tray: trayModel; controller: reminderController; settings: {...} }
// C++ reads inputRect, wantLarge and expanded (src/ui/surface_window.h)
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    required property QtObject hub
    property QtObject tray: null
    property QtObject controller: null
    property var settings: ({})
    property string forcedState: "" // shots: idle | compact | expanded | focus
    property string forcedPage: ""  // shots: card id or "tray"
    property int pad: 16            // = ScreenManager::kPad
    property string mode: "rest"    // rest | expanded (what the pointer asked for)
    property string pageId: ""
    property int rev: 0

    readonly property int pillH: 36 // = ScreenManager::kPillHeight
    readonly property bool alwaysShowPill: settings.alwaysShowPill !== false
    readonly property int hoverHoldMs: settings.hoverHoldMs !== undefined ? settings.hoverHoldMs : 300
    readonly property bool lively: !!settings.livelyBars

    // the hub's rows as live model objects (a level change updates only what reads it)
    Instantiator {
        id: rows
        model: root.hub
        delegate: QtObject { readonly property var card: model }
        onObjectAdded: root.rev++
        onObjectRemoved: root.rev++
    }
    Connections {
        target: root.hub
        function onRowsMoved() { root.rev++ }
        function onModelReset() { root.rev++ }
    }
    readonly property var cards: {
        rev
        const a = []
        for (let i = 0; i < rows.count; ++i)
            if (rows.objectAt(i) && rows.objectAt(i).card)
                a.push(rows.objectAt(i).card)
        return a
    }
    readonly property var live: cards.filter(c => c.urgency >= 1)
    readonly property var interrupt: controller && controller.card && controller.card.id ? controller.card : null
    readonly property bool leaving: !!controller && !!controller.leaving
    readonly property var approval: cards.find(c => c.kind === "approval" && c.urgency >= 2) || null
    readonly property var focusCard: interrupt && !leaving ? interrupt : approval
    readonly property var main: live.length ? live[0] : null
    readonly property var second: live.length > 1 ? live[1] : null
    readonly property var pages: {
        const p = cards.map(c => ({ id: c.id, card: c }))
        if (tray)
            p.push({ id: "tray" })
        return p
    }
    readonly property var pinned: tray ? tray.pinned : []

    readonly property string shown: forcedState !== "" ? forcedState : focusCard ? "focus"
                                  : mode === "expanded" ? "expanded" : main ? "compact" : "idle"
    readonly property bool open: shown === "expanded" || shown === "focus"
    readonly property bool expanded: open
    readonly property bool split: shown === "compact" && !!second
    readonly property bool hiddenIdle: shown === "idle" && !alwaysShowPill && pinned.length === 0 && !hover.hovered
    readonly property bool morphing: shell.morphing || bubbleX.running
    readonly property bool wantLarge: open || morphing || menu.opened
    readonly property rect inputRect: menu.opened ? Qt.rect(0, 0, width, height)
        : hiddenIdle ? Qt.rect(width / 2 - 70, pad, 140, pillH)
        : split ? Qt.rect(shell.x, shell.y, bubble.x + bubble.width - shell.x, shell.height)
        : Qt.rect(shell.x, shell.y, shell.width, shell.height)

    implicitWidth: 480
    implicitHeight: 640

    function expandTo(id) {
        pageId = id !== "" ? id : main ? main.id : cards.length ? cards[0].id : "tray"
        mode = "expanded"
    }
    function act(card, actionId) {
        if (interrupt && card.id === interrupt.id)
            controller.act(actionId)
        else
            hub.activate(card.id, actionId)
    }
    function fadeIn(item) {
        if (Theme.reducedMotion || !item)
            return
        fader.target = item
        scaler.target = item
        intro.restart()
    }
    ParallelAnimation {
        id: intro
        OpacityAnimator { id: fader; from: 0; to: 1; duration: Theme.durBase }
        ScaleAnimator { id: scaler; from: 0.96; to: 1; duration: Theme.durSlow * 0.7; easing.type: Easing.OutCubic }
    }

    Timer { id: holdTimer; interval: Math.max(1, root.hoverHoldMs); onTriggered: root.expandTo("") }
    Timer { id: leaveTimer; interval: 400; onTriggered: if (!menu.opened) root.mode = "rest" }
    Timer { id: menuLeaveTimer; interval: 1200; onTriggered: menu.close() }
    onShownChanged: if (shown !== "expanded" && menu.opened) menu.close()

    readonly property int compactW: Math.max(200, Math.min(340, 16 + lead.implicitWidth + 104 + trail.implicitWidth + 16))
    readonly property int idleW: pinned.length ? 40 + pinned.length * 26 : 128
    readonly property real openH: expandedLoader.item ? expandedLoader.item.implicitHeight : 200

    // the second live activity: grows out from behind the pill and stops beside it
    IslandShape {
        id: bubble
        y: root.pad
        z: -1
        x: root.split ? shell.x + shell.width + 7 : shell.x + shell.width - root.pillH
        Behavior on x { NumberAnimation { id: bubbleX; duration: Theme.durSlow * 0.8; easing.type: Easing.BezierSpline; easing.bezierCurve: bubble.curve } }
        targetWidth: root.pillH
        targetHeight: root.pillH
        visible: root.split || bubbleX.running
        CompactSlot { anchors.centerIn: parent; card: root.second; role: "minimal" }
        TapHandler { onTapped: root.expandTo(root.second ? root.second.id : "") }
    }

    IslandShape {
        id: shell
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.pad
        visible: !root.hiddenIdle
        targetWidth: root.open ? 420 : root.shown === "compact" ? root.compactW : root.idleW
        targetHeight: root.open ? root.openH : root.pillH
        radius: root.open ? 34 : root.pillH / 2
        shadow: root.open
        fill: root.shown === "focus" && Island.highRisk(root.focusCard) ? "#1e0507" : "#000000"

        TapHandler {
            enabled: root.forcedState === "" && !root.open
            onTapped: { holdTimer.stop(); root.expandTo("") }
        }
        Row { // idle: the pinned tray items
            visible: root.shown === "idle" && root.pinned.length > 0
            anchors.centerIn: parent
            spacing: 6
            Repeater {
                model: root.pinned
                Item {
                    required property var modelData
                    width: 20; height: 20
                    Image { anchors.fill: parent; visible: modelData.iconSource !== ""; source: modelData.iconSource; sourceSize: Qt.size(40, 40) }
                    BrandIcon { anchors.fill: parent; visible: modelData.iconSource === "" && modelData.look.startsWith("brand:"); brand: modelData.look.slice(6); size: 18; colored: true }
                    Icon { anchors.centerIn: parent; visible: modelData.iconSource === "" && modelData.look.startsWith("glyph:"); name: modelData.look.slice(6); size: 17; color: "#ffffff" }
                    TapHandler { onTapped: root.tray.activate(modelData.key, 0, 0) }
                }
            }
        }
        Item { // compact: leading + trailing
            id: compact
            anchors.fill: parent
            visible: root.shown === "compact"
            onVisibleChanged: if (visible) root.fadeIn(compact)
            CompactSlot { id: lead; x: lead.implicitWidth >= 22 ? 7 : 12; anchors.verticalCenter: parent.verticalCenter; card: root.main; role: "leading" }
            CompactSlot {
                id: trail
                anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter
                card: root.main; role: "trailing"; lively: root.lively
            }
        }
        Loader {
            id: expandedLoader
            width: 420
            active: root.open // lazy: the pages exist only while open
            onLoaded: root.fadeIn(item)
            sourceComponent: ExpandedView {
                hub: root.hub
                tray: root.tray
                pages: root.pages
                pageId: root.forcedPage !== "" ? root.forcedPage : root.pageId
                focusCard: root.shown === "focus" ? root.focusCard : null
                focusBusy: root.leaving
                lively: root.lively
                onPageRequested: id => root.pageId = id
                onAct: (card, id) => root.act(card, id)
                onMenuRequested: (key, x, y) => root.openTrayMenu(key, x, y)
            }
        }
    }

    // hover covers the pill and the bubble; holding it expands, leaving collapses
    Item {
        x: root.inputRect.x; y: root.inputRect.y; width: root.inputRect.width; height: root.inputRect.height
        HoverHandler {
            id: hover
            enabled: root.forcedState === ""
            onHoveredChanged: {
                if (hovered) {
                    leaveTimer.stop()
                    menuLeaveTimer.stop()
                    if (!root.open && root.hoverHoldMs > 0)
                        holdTimer.restart()
                } else {
                    holdTimer.stop()
                    if (menu.opened)
                        menuLeaveTimer.restart()
                    else if (root.mode === "expanded")
                        leaveTimer.restart()
                }
            }
        }
    }

    // ---- the tray item menu, drawn by the island ----
    readonly property alias trayMenu: menu
    function closeTrayMenu() { menu.close() }
    property point menuAnchor: Qt.point(0, 0)
    property string menuPending: ""
    function openTrayMenu(key, sceneX, sceneY) {
        if (!tray)
            return
        menuAnchor = root.mapFromItem(null, sceneX, sceneY)
        menuPending = key
        const g = root.mapToGlobal(menuAnchor.x, menuAnchor.y)
        tray.contextMenu(key, Math.round(g.x), Math.round(g.y))
    }
    Connections {
        target: root.tray
        function onMenuChanged() {
            if (root.tray.menu.length && root.tray.menuKey === root.menuPending) {
                menu.model = root.tray.menu
                if (!menu.opened)
                    menu.openAt(root.menuAnchor.x, root.menuAnchor.y)
            } else if (!root.tray.menu.length && menu.opened) {
                menu.close()
            }
        }
    }
    MouseArea { // a click anywhere else on the surface closes the menu
        anchors.fill: parent
        z: 9
        enabled: menu.opened
        visible: enabled
        acceptedButtons: Qt.AllButtons
        onPressed: menu.close()
    }
    MenuPopup {
        id: menu
        z: 10
        fill: "#1c1c1e" // one step above the island's black, like iOS menus over the Dynamic Island
        onTriggered: entry => root.tray.menuEvent(entry.id)
        onSubmenuOpened: entry => root.tray.menuAboutToShow(entry.id)
        onClosed: {
            root.menuPending = ""
            if (root.tray)
                root.tray.closeMenu()
            if (!hover.hovered && root.mode === "expanded")
                leaveTimer.restart()
        }
    }
}
