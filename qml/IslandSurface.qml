// IslandSurface: the island on one screen, one black shape (HxUi IslandShape) on a fully transparent surface, centred
// at the top, growing downward only. In the panel strip (placement=panel) it hangs from the screen's top edge (岛仔's
// notch, HX-Island#80): square top corners with concave ears (NotchEars), the bottom corners round. States:
//   idle      nothing ([island] alwaysShowPill=false, default): only a thin strip at the top edge takes the pointer;
//             with alwaysShowPill the resident pill (ResidentRow: battery, time, weather, AI quota rings), or the
//             pinned tray icons
//   hint      the first 2.5 s after start with nothing live: the resident pill, so the island says what it is
//   compact   one live activity, chosen by pager (PageFocus): the pinned page, else the user's pick while live, else
//             the top live activity (hub.compact, island.js liveRank), kept until a strictly higher one goes live:
//             face or album art + glyph and short label + the live part (song bars, level, ring). A second activity
//             as a bubble beside it only with [island] splitBubble=true
//   expanded  hover 300 ms or click: the 520 x 176 notch (ExpandedView): one page of config `pages` at a time,
//             flipped by the ‹ › discs, the dots, the wheel or a swipe, only by the user's hand; a transient activity
//             (voice input, a code, a reminder firing) is its own small island instead, with no frame (ExpandedView.solo)
//   focus     an interrupt (urgency 3, every screen) or an approval (urgency >= 2): that card alone until answered
//   drop      files dragged onto the top edge: a drop target; dropping puts them on the shelf and opens its page
// Expanding grows the same shape in place with a small overshoot; collapsing fades the content out (100 ms), then
// shrinks the shape on the same curve. The surface is full size from hover until the shape has settled, so no resize
// is ever visible; nothing animates while idle.
//   IslandSurface { hub: Hub; pager: pageFocus; tray: trayModel; controller: reminderController; settings: {...} }
// C++ reads inputRect, wantLarge and expanded (src/ui/surface_window.h)
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    required property QtObject hub
    required property QtObject pager // PageFocus (src/ui/page_focus.h), one for every screen
    property QtObject tray: null
    property QtObject controller: null
    property QtObject audio: null    // AudioLevels (src/ui/audio_levels.h): the song bars' and the light's levels
    property QtObject palette: null  // ArtPalette (src/ui/art_palette.h): the album art's colours
    property var settings: ({})
    property string forcedState: "" // shots: idle | compact | expanded | focus
    property string forcedPage: ""  // shots: card id or "tray"
    signal pointerEntered()
    // px above the pill inside the surface: (panel - pillH) / 2 centres it in the panel strip (settings.pillTop)
    property int pad: settings.pillTop !== undefined ? settings.pillTop : 7
    property string mode: "rest"    // rest | expanded (what the pointer asked for)
    property int rev: 0
    property bool holdOpen: false   // collapsing: the shape keeps its open size while the content fades out
    property real heldH: 0          // that size: the page under the fading content may still change (an answered
                                    // approval leaves focus), which must not move the shape before it shrinks
    property bool closing: false    // collapsing: until the shape is back to pill size
    property bool introHint: false  // the first 2.5 s after start
    property var clockNow: null     // shots: the open island's clock
    property string hintTime: "" // shots: the resident pill's clock ("" the live one)
    readonly property bool dropping: dropZone.over // files are being dragged over the island

    readonly property int pillH: 36 // = ScreenManager::kPillHeight
    // hanging from the screen's top edge (placement=panel): the shape starts at y 0, so a pill-sized shape is the
    // strip down to the pill's bottom and the open island is a notch with ears
    readonly property bool notch: settings.inPanel !== false
    readonly property int barH: notch ? pillH + pad : pillH
    property string navId: "" // a page with no card the user flipped to ("page:<key>"), for this opening
    readonly property bool alwaysShowPill: !!settings.alwaysShowPill
    readonly property int hoverHoldMs: settings.hoverHoldMs !== undefined ? settings.hoverHoldMs : 300

    // the hub's rows as live model objects (a level change updates only what reads it)
    Instantiator {
        id: rows
        model: root.hub
        delegate: QtObject { readonly property var card: model }
        onObjectAdded: root.rev++
        onObjectRemoved: root.rev++
    }
    // a move is re-read once the Instantiator has caught up with the hub: read at the hub's rowsMoved, its row
    // objects still sit at their old rows and read another card's roles, so a page id mapped onto the wrong card
    // (the owner's Tokei page under the network glyph)
    function recount() { Qt.callLater(() => root.rev++) }
    Connections {
        target: root.hub
        function onRowsMoved() { root.recount() }
        function onModelReset() { root.recount() }
    }
    readonly property var cards: {
        rev
        const a = []
        for (let i = 0; i < rows.count; ++i)
            if (rows.objectAt(i) && rows.objectAt(i).card)
                a.push(rows.objectAt(i).card)
        return a
    }
    readonly property var compactKinds: hub && hub.compact !== undefined ? hub.compact : Island.compactDefault
    // the windows the user is looking at: an activity of theirs is not live (no pill, no bubble) while in front
    readonly property var frontApps: hub && hub.frontApps !== undefined ? hub.frontApps : []
    readonly property var live: Island.liveCards(cards, compactKinds, frontApps)
    readonly property var cardById: {
        const m = {}
        for (const c of cards)
            m[c.id] = c
        return m
    }
    // re-evaluated when a card's kind, activity or urgency changes, not only when rows come and go
    readonly property var pagerInput: cards.filter(c => Island.template(c) !== "osd")
                                           .map(c => ({ id: c.id, rank: Island.liveRank(c, compactKinds, frontApps) }))
    onPagerInputChanged: pager.sync(pagerInput, tray ? ["tray"] : [])
    readonly property var interrupt: controller && controller.card && controller.card.id ? controller.card : null
    readonly property bool leaving: !!controller && !!controller.leaving
    readonly property var approval: cards.find(c => c.kind === "approval" && c.urgency >= 2) || null
    readonly property var focusCard: interrupt && !leaving ? interrupt : approval
    // a live voice input, code or reminder: shown over the open island's page, never a page of its own
    readonly property var transientCard: live.find(c => Island.isTransient(c) && Island.template(c) !== "osd" && c !== focusCard) || null
    readonly property var quotaCard: cards.find(c => Island.template(c) === "quota" && c.items && c.items.length) || null
    readonly property int battery: hub && hub.battery !== undefined ? hub.battery : -1
    // a system notice (volume, brightness, a lock key, the input method, power, Bluetooth) takes the pill for its
    // moment and hands it back; it is never a page
    readonly property var notice: Island.notice(cards)
    readonly property var main: notice || cardById[pager.compact] || null
    readonly property var second: live.find(c => c !== main) || null
    // the pages: PageFocus keeps this list fixed while the island is open (new activity waits for the next opening)
    readonly property list<string> pageIds: pager.order
    readonly property var pinned: tray ? tray.pinned : []
    // config.json weather.pill: the cached weather (glyph + temperature) beside the hint's clock and in the idle pill
    readonly property var weatherPill: cards.find(c => Island.template(c) === "weather" && c.detail && c.detail.pill && c.value) || null

    readonly property bool hinting: forcedState === "" && mode !== "expanded" && !focusCard && !main && introHint
    readonly property string shown: forcedState !== "" ? forcedState : focusCard ? "focus"
                                  : mode === "expanded" ? "expanded" : dropping ? "drop"
                                  : main ? "compact" : hinting ? "hint" : "idle"
    readonly property bool open: shown === "expanded" || shown === "focus"
    readonly property bool expanded: open
    // the providers that only read while the island is open (net rate, proxy traffic, backups, stats) start as the
    // pointer arrives, so their cards are in before the pages lock at opening (C++ folds this into Hub.setExpanded)
    readonly property bool warm: open || closing || holdTimer.running
    // the pages are created and laid out (pagesReady) before the shape starts growing, so the morph heads for
    // the final height from its first frame instead of re-targeting when the page's layout settles
    property bool pagesLoaded: false
    property bool pagesReady: false
    readonly property bool bigShape: (open && pagesReady) || holdOpen
    readonly property bool split: settings.splitBubble === true && shown === "compact" && !!second
    readonly property bool hiddenIdle: shown === "idle" && !alwaysShowPill && pinned.length === 0
    // full size from the moment the pointer arrives (the surface is ready before the shape grows) until the shape
    // is back at pill size; the small surface is the panel strip, which holds every pill-sized morph (hint, compact,
    // idle, the bubble)
    readonly property bool wantLarge: open || closing || menu.opened || hover.inside || dropping
    // the open page asks to stay (保持展开, or a file being dragged out of the shelf): leaving does not collapse
    readonly property bool held: !!expandedLoader.item && (expandedLoader.item.keepOpen || expandedLoader.item.dragging)
    onHeldChanged: if (!held && mode === "expanded" && !hover.inside) leaveTimer.restart()
    readonly property int dropW: 300
    readonly property int dropH: 84
    // open: the tallest the shape has been since it opened, so a shorter page picked from the glyph row does not
    // shrink the shape out from under the pointer and collapse the island
    property real openPeakH: 0
    readonly property rect inputRect: menu.opened ? Qt.rect(0, 0, width, height)
        // the drop target with some room around it, fixed while the shape grows, so the drag does not slip off it
        : shown === "drop" ? Qt.rect((width - dropW) / 2 - 24, 0, dropW + 48, pad + dropH + 24)
        : hiddenIdle ? Qt.rect(width / 2 - 80, 0, 160, 4) // the screen's top edge only: the panel stays clickable
        // from the screen's top edge down, so the pointer that opened it from the edge keeps it open
        : split ? Qt.rect(shell.x, 0, bubble.x + bubble.width - shell.x, shell.y + shell.height)
        : Qt.rect(shell.x - ears.size, 0, shell.width + 2 * ears.size, shell.y + Math.max(shell.height, open ? openPeakH : 0))

    implicitWidth: 640 // = ScreenManager::kIslandWidth: the notch with its ears and room for the tray menu
    implicitHeight: 640

    // id "": the page pager opens on (the pinned one, the user's last pick, or what the pill shows)
    function expandTo(id) {
        mode = "expanded"
        if (id !== "")
            choosePage(id)
    }
    // a card or the tray goes through PageFocus (the island opens there next time); a page with no card is only
    // remembered for this opening
    function choosePage(id) {
        if (id.indexOf("page:") === 0) {
            navId = id
        } else {
            navId = ""
            pager.choose(id)
        }
    }
    function act(card, actionId) {
        if (interrupt && card.id === interrupt.id)
            controller.act(actionId)
        else
            hub.activate(card.id, actionId)
    }
    // collapse: fade the content out, then let the shape shrink (bigShape false), then drop the content
    onOpenChanged: {
        openPeakH = 0
        navId = ""
        if (open) {
            pager.setOpen(true)
            outro.stop()
            holdOpen = false
            closing = false
            openPages()
        } else {
            pagesReady = false
            if (expandedLoader.item && !Theme.reducedMotion) {
                heldH = shell.height
                holdOpen = true
                closing = true
                outro.target = expandedLoader.item
                outro.restart()
            } else {
                pagesLoaded = false
                pager.setOpen(false)
            }
        }
    }
    // the pages stay locked until the content has faded and the shape is back at pill size
    onClosingChanged: if (!closing && !open) pager.setOpen(false)
    function openPages() {
        pagesLoaded = true // synchronous Loader: the item exists on the next line
        if (expandedLoader.item) {
            expandedLoader.item.opacity = 1
            expandedLoader.item.settle()
        }
        pagesReady = true
    }
    OpacityAnimator {
        id: outro
        from: 1; to: 0
        duration: 100
        onFinished: {
            root.holdOpen = false // the shape starts shrinking on the same curve it grew with
            if (!shell.morphing && !root.open) { // nothing to shrink (same size): done at once
                root.closing = false
                root.pagesLoaded = false
            }
        }
    }
    Connections {
        target: shell
        function onMorphingChanged() {
            if (!shell.morphing && !root.holdOpen && root.closing) {
                root.closing = false
                root.pagesLoaded = root.open // the pages go only once the shape is back at pill size
            }
        }
    }
    Timer { id: introTimer; interval: 2500; onTriggered: root.introHint = false }
    Component.onCompleted: {
        pager.sync(pagerInput, tray ? ["tray"] : []) // the drawer is a page even before any card arrives
        if (open) {
            pager.setOpen(true)
            openPages()
        }
        if (forcedState !== "")
            return
        introHint = true
        introTimer.start()
    }
    Component.onDestruction: if (open) pager.setOpen(false)
    focus: true
    Keys.onEscapePressed: if (open && !focusCard) mode = "rest" // keyboard only reaches the island while it is open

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
    Timer { id: leaveTimer; interval: 400; onTriggered: if (!menu.opened && !root.held) root.mode = "rest" }
    // after a drop the pointer may not move again over the island: collapse unless it is there
    Timer { id: afterDrop; interval: 1800; onTriggered: if (!hover.inside && !root.held && root.mode === "expanded") root.mode = "rest" }
    Timer { id: menuLeaveTimer; interval: 1200; onTriggered: menu.close() }
    onShownChanged: if (shown !== "expanded" && menu.opened) menu.close()

    // as wide as what it says, 120..340: the label takes what the face and the live part leave, and elides
    readonly property int compactW: notice ? osdPill.implicitWidth : Math.max(120, Math.min(340, 7 + lead.implicitWidth + 8 + label.naturalWidth
                                                           + (trail.implicitWidth > 0 ? 10 + trail.implicitWidth : 0) + 12))
    readonly property int hintW: resident.implicitWidth + 48 // 岛仔's ~20 px ends, at our scale
    readonly property int idleW: pinned.length ? 40 + pinned.length * 26 : hintW
    readonly property int idleH: pinned.length || notch ? barH : 26
    readonly property real openH: expandedLoader.item ? expandedLoader.item.implicitHeight : 176
    readonly property real openW: expandedLoader.item ? expandedLoader.item.implicitWidth : 520
    // a transient activity open on its own (ExpandedView.solo): its own small island, as 岛仔's notices, rounder
    readonly property bool soloOpen: !!expandedLoader.item && !!expandedLoader.item.solo
    // HX_ISLAND_FRAMELOG: what the open shape heads for and why ([frame] lines show where it is)
    onOpenHChanged: if (settings.frameLog && expandedLoader.item)
        console.info("[page]", expandedLoader.item.shownId, "openH", openH)

    // the song on screen while it plays (the compact pill's, or the open media page's): its light shines out of the
    // shape. Music only: a video has its own picture
    readonly property var glowCard: {
        const c = shown === "compact" ? main
                : shown === "expanded" && expandedLoader.item ? expandedLoader.item.card : null
        return c && Island.template(c) === "media" && !Island.video(c) && c.active ? c : null
    }
    AmbientGlow {
        z: -2
        shape: shell
        card: root.glowCard
        audio: root.audio
        palette: root.palette
        roomX: (root.width - shell.width) / 2
        roomY: root.height - shell.y - shell.height
    }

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

    // the notch's ears: tiny on the pill, full size on the open island (daozai lerps its flare by the open height)
    NotchEars {
        id: ears
        readonly property real open: Math.max(0, Math.min(1, (shell.height - root.barH) / Math.max(1, 176 - root.barH)))
        visible: root.notch && shell.visible
        opacity: shell.opacity
        size: root.notch ? 6 + 18 * open : 0
        x: shell.x
        y: 0
        width: shell.width
        color: shell.fill
    }
    IslandShape {
        id: shell
        objectName: "islandShell" // HX_ISLAND_FRAMELOG reads its size per frame (surface_window.cpp)
        anchors.horizontalCenter: parent.horizontalCenter
        // centred on the panel strip while pill sized, then pinned to pillTop so it grows downward only
        y: root.notch ? 0 : Math.max(root.pad, root.pad + (root.pillH - height) / 2)
        // fades away into idle instead of vanishing; fades in from the small pill it then grows out of
        opacity: root.hiddenIdle && !root.closing ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Theme.durBase } }
        visible: opacity > 0
        targetWidth: root.bigShape ? root.openW : root.shown === "drop" ? root.dropW : root.shown === "compact" ? root.compactW : root.shown === "hint" ? root.hintW : root.idleW
        onHeightChanged: if (root.open) root.openPeakH = Math.max(root.openPeakH, height)
        targetHeight: root.holdOpen ? root.heldH : root.bigShape ? root.openH : root.shown === "drop" ? root.dropH : root.shown === "compact" || root.shown === "hint" ? root.barH : root.idleH
        radius: root.bigShape ? (root.soloOpen ? Math.min(22, targetHeight / 2.4) : 32) : root.shown === "drop" ? 26 : root.notch ? Math.min(14, targetHeight / 2) : targetHeight / 2
        shadow: false // Apple's island: pure black on nothing, no halo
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
                PinnedTrayIcon { required property var modelData; item: modelData; onActivated: key => root.tray.activate(key, 0, 0) }
            }
        }
        Rectangle { // hanging from the top edge: the top corners are square, only the bottom ones round
            visible: root.notch
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: Math.min(parent.height / 2, shell.radius + 1)
            color: shell.fill
            z: -1
        }
        ResidentRow { // idle (alwaysShowPill) and the hint: battery, the time, the resident items (ref compact.png)
            id: resident
            visible: (root.shown === "hint" || (root.shown === "idle" && root.pinned.length === 0)) && !root.closing
            onVisibleChanged: if (visible) root.fadeIn(resident)
            anchors.centerIn: parent
            battery: root.battery
            weather: root.weatherPill
            quota: root.quotaCard
            time: root.hintTime
        }
        Item { // compact: face / art, the activity's glyph + short label, its live part; never drawn past the pill
            id: compact
            anchors.fill: parent
            clip: true
            visible: root.shown === "compact" && !root.closing
            onVisibleChanged: if (visible) root.fadeIn(compact)
            OsdPill { id: osdPill; anchors.fill: parent; visible: !!root.notice; card: root.notice }
            CompactSlot { id: lead; x: 7; anchors.verticalCenter: parent.verticalCenter; card: root.notice ? null : root.main; role: "leading" }
            CompactSlot {
                id: label
                anchors.left: lead.right; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter
                card: root.notice ? null : root.main; role: "label"
                maxWidth: root.compactW - 7 - lead.implicitWidth - 8 - (trail.implicitWidth > 0 ? 10 + trail.implicitWidth : 0) - 12
            }
            CompactSlot {
                id: trail
                anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
                card: root.notice ? null : root.main; role: "trailing"; audio: root.audio; palette: root.palette; shown: compact.visible
            }
        }
        ShelfDropHint { // drop: the shelf's drop target
            id: dropHint
            objectName: "dropTarget"
            visible: root.shown === "drop" && !root.closing
            onVisibleChanged: if (visible) root.fadeIn(dropHint)
            anchors.centerIn: parent
        }
        Loader {
            id: expandedLoader
            width: root.openW
            active: root.pagesLoaded // lazy: the pages exist only while open (and fading out)
            onLoaded: root.fadeIn(item)
            sourceComponent: ExpandedView {
                hub: root.hub
                tray: root.tray
                pageIds: root.pageIds
                cardById: root.cardById
                pageId: root.forcedPage !== "" ? root.forcedPage : root.navId !== "" ? root.navId : root.pager.page
                pageKeys: root.hub && root.hub.pages !== undefined ? root.hub.pages : []
                battery: root.battery
                clockNow: root.clockNow
                hoverSwitch: !!root.hub && !!root.hub.pageHoverSwitch
                transientCard: root.shown === "focus" ? null : root.transientCard
                pinnedId: root.pager.pinned
                focusCard: root.shown === "focus" ? root.focusCard : null
                focusBusy: root.leaving
                onPageRequested: id => root.choosePage(id)
                onSettingsRequested: if (root.settings.configUrl) Qt.openUrlExternally(root.settings.configUrl)
                onPinRequested: id => id === root.pager.pinned ? root.pager.unpin() : root.pager.pin(id)
                onAct: (card, id) => root.act(card, id)
                onAnswer: (card, text) => root.hub.answer(card.id, text)
                onMenuRequested: (key, x, y) => root.openTrayMenu(key, x, y)
            }
        }
        Rectangle { // dragging files over the open island
            anchors.fill: parent
            z: 2
            radius: shell.radius // parent is the shape's content item, which has no radius
            visible: root.dropping && root.open
            color: Qt.rgba(0, 0, 0, 0.86)
            ShelfDropHint { anchors.fill: parent; anchors.margins: 14; detail: false }
        }
    }

    // files dragged from another app onto the top edge (the idle strip is the hot zone): the drop target opens.
    // A drag out of the shelf itself is not taken back in
    ShelfDropArea {
        id: dropZone
        x: root.inputRect.x; y: root.inputRect.y; width: root.inputRect.width; height: root.inputRect.height
        enabled: root.forcedState === ""
        refuse: !!root.focusCard || (!!expandedLoader.item && expandedLoader.item.dragging)
        onFilesDropped: urls => {
            root.hub.activate("shelf/files", "add:" + urls.join("\r\n"))
            Qt.callLater(() => root.expandTo("shelf/files"))
            afterDrop.restart()
        }
    }
    // hover covers the pill and the bubble (inputRect); holding it expands, leaving collapses. The handler sits on
    // the root, not on an item laid over the shape: Qt hands a hover to the topmost subtree that takes it and its
    // ancestors only, so a HoverHandler on an item over the shape kept every HoverHandler inside the shape (tray
    // icons, the glyph row) from ever being hovered (#36). The root is an ancestor of all of them
    HoverHandler {
        id: hover
        enabled: root.forcedState === ""
        readonly property bool inside: hovered && point.position.x >= root.inputRect.x
            && point.position.x <= root.inputRect.x + root.inputRect.width
            && point.position.y >= root.inputRect.y && point.position.y <= root.inputRect.y + root.inputRect.height
        onInsideChanged: {
            if (inside) {
                root.pointerEntered()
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

    // ---- the tray item menu, drawn by the island (TrayMenuLayer) ----
    readonly property alias trayMenu: menuLayer.popup
    function closeTrayMenu() { menu.close() }
    function openTrayMenu(key, sceneX, sceneY) { menuLayer.openFor(key, root.mapFromItem(null, sceneX, sceneY)) }
    TrayMenuLayer {
        id: menuLayer
        anchors.fill: parent
        z: 9
        tray: root.tray
        onClosed: if (!hover.inside && root.mode === "expanded") leaveTimer.restart()
    }
    readonly property QtObject menu: menuLayer.popup
}
