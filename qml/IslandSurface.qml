// IslandSurface: the island on one screen, one black shape (HxUi IslandShape) on a fully transparent surface, centred
// in the top panel strip (pillTop px from the screen edge), growing downward only. Four states:
//   idle      岛仔's resident bar ([island] alwaysShowPill=true, default); with alwaysShowPill=false only a thin strip at the screen's top edge takes the
//             pointer; pinned tray icons replace the bar
//   hint      the first 2.5 s after start with nothing live: face + 灵动岛 + the time, so the island says what it is.
//             Hovering never shows it: holding the pointer on the top edge grows the island straight from idle to
//             expanded in one morph, with no stop at a pill size on the way
//   compact   one live activity, chosen by pager (PageFocus): the pinned page, else the page the user picked while
//             it is live, else the top live activity by Apple's priority (hub.compact: approval > voice > reminder >
//             media > progress; island.js liveRank), kept until a strictly higher one goes live. Explained: face (or album art) + glyph and short label (♪ title, 需要授权, 该喝水啦,
//             正在听写) + the live part (song bars, level, ring). Stats and toggles never show here. A second
//             activity as a bubble beside it only with [island] splitBubble=true
// Expanding grows the same shape in place (top centre fixed, sideways symmetric, downward) with a small overshoot;
// collapsing is the reverse: the content fades out (100 ms), then the shape shrinks back on the same curve, then the
// pill's content fades in. The surface is made full size on hover (before it grows) and shrunk only after the shape
// has settled, so no resize is ever visible.
//   expanded  hover 300 ms or click: 420 px wide, one activity at a time, the glyph row (also the page indicator), the tray drawer. The page
//             is pager.page: it changes only by the user's hand (tap, wheel, swipe), never by a card update
//   focus     an interrupt (urgency 3, every screen: the water reminder, a high-risk approval) or an approval
//             (urgency >= 2): expanded on that card alone until it is answered
//   drop      files dragged onto the top edge: a drop target; dropping puts them on the shelf (shelf provider) and
//             opens its page. Over the open island the same words cover the page
// Only the shape and its content move, nothing animates while idle.
//   IslandSurface { hub: Hub; pager: pageFocus; tray: trayModel; controller: reminderController; settings: {...} }
// C++ reads inputRect, wantLarge and expanded (src/ui/surface_window.h)
import QtQuick
import HxUi
import "island.js" as Island
import "dzanim.js" as A
import "dzbar.js" as DzBar
import "dzclock.js" as Clock
import "dzweather.js" as DzWeather
import "dzshape.js" as DzShape
import HxIsland.Dz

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
    // 形状 (config appearance.shape, settings 外观): 刘海 by default (岛仔's island_shape Notch, daozai src/model.rs:575)
    // hangs from the screen's top edge; 胶囊 floats below it, centred on the panel strip (settings.pillTop) or
    // 岛仔's PILL_GAP 6 under the edge (src/app.rs:75)
    readonly property bool capsule: !!hub && hub.islandShape === "capsule"
    property int pad: !capsule ? 0 : settings.pillTop > 0 ? settings.pillTop : Dz.kPILL_GAP
    property string mode: "rest"    // rest | expanded (what the pointer asked for)
    property int rev: 0
    property bool closing: false    // collapsing: until the shape is back to pill size
    property bool introHint: false  // the first 2.5 s after start
    property string hintTime: ""
    readonly property bool dropping: dropZone.over // files are being dragged over the island

    // 岛仔's collapsed island is 30 tall whatever it shows (src/app.rs:58 BAR_H): the resident bar, a live activity's
    // pill and the hint alike (= ScreenManager::kPillHeight)
    readonly property int pillH: Dz.kBAR_H
    readonly property bool alwaysShowPill: settings.alwaysShowPill !== undefined ? !!settings.alwaysShowPill : true // 岛仔 always shows its resident bar
    // the resident clock (通用 › 时间日期格式, live from the settings window): one single-shot timer aimed at the next
    // minute (the next second only with 显示秒数 on while the bar is on screen); nothing ticks while the bar is hidden
    readonly property var clockOpts: ({ h12: pref("general.clock_12h", general.clock_12h === true),
                                        seconds: pref("general.show_seconds", general.show_seconds === true),
                                        period: pref("general.period", general.period || "none"),
                                        date: pref("general.resident_date", general.resident_date || "off") })
    readonly property bool clockShown: shown === "idle" && showItem("show_clock") && !hiddenIdle
    property string clockNow: Clock.format(new Date(), clockOpts)
    function tickClock() {
        const d = new Date()
        clockNow = Clock.format(d, clockOpts)
        clockTimer.interval = Clock.msToNext(d, clockOpts.seconds)
        clockTimer.restart()
    }
    onClockOptsChanged: tickClock()
    onClockShownChanged: if (clockShown) tickClock()
    Timer { id: clockTimer; objectName: "clockTimer"; repeat: false; running: false; onTriggered: if (root.clockShown) root.tickClock() }
    readonly property int hoverHoldMs: settings.hoverHoldMs !== undefined ? settings.hoverHoldMs : 300
    // 展开速度 (general.expand_speed): 岛仔's hover dwell before opening and its spring rate (daozai src/model.rs:1029-1045).
    // hoverHoldMs 0 still means click only
    readonly property string expandSpeed: root.general.expand_speed || "normal"
    readonly property real motionRate: A.motionRate(expandSpeed)
    readonly property int hoverDelayMs: Math.round(A.hoverDelay(expandSpeed, false) * 1000)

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
    readonly property var allCards: {
        rev
        const a = []
        for (let i = 0; i < rows.count; ++i)
            if (rows.objectAt(i) && rows.objectAt(i).card)
                a.push(rows.objectAt(i).card)
        return a
    }
    // a desktop notification (notify/banner) is a state of the island, not a page or an activity
    readonly property var cards: allCards.filter(c => c.kind !== "banner")
    // 提醒总开关 (notify.enabled, settings 消息提醒): off, no banner drops down; the 消息 page still lists them
    readonly property var bannerCard: pref("notify.enabled", true) ? (allCards.find(c => c.kind === "banner") || null) : null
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
    // every 岛仔 page in its order (island.js pagerEntries): cards plus card-less pages, so each page shows its empty state
    // PageRegistry (page_registry.h, a context property): pages with nothing to show leave the pager
    readonly property var visiblePages: typeof PageRegistry !== "undefined" && PageRegistry ? PageRegistry.visiblePages : null
    readonly property var pagerInput: Island.pagerEntries(cards, compactKinds, frontApps, hub && hub.pagesEnabled ? hub.pagesEnabled : null,
                                                         hub && hub.pagesOrder ? hub.pagesOrder : null, visiblePages)
    onPagerInputChanged: pager.sync(pagerInput, tray ? ["tray"] : [])
    readonly property var interrupt: controller && controller.card && controller.card.id ? controller.card : null
    readonly property bool leaving: !!controller && !!controller.leaving
    readonly property var approval: cards.find(c => c.kind === "approval" && c.urgency >= 2) || null
    readonly property var focusCard: interrupt && !leaving ? interrupt : approval
    // a system notice (volume, brightness, a lock key, the input method, power, Bluetooth) takes the pill for its
    // moment and hands it back; it is never a page
    readonly property var notice: Island.notice(cards)
    readonly property var main: notice || cardById[pager.compact] || null
    readonly property var second: live.find(c => c !== main) || null
    // the pages: PageFocus keeps this list fixed while the island is open (new activity waits for the next opening)
    readonly property list<string> pageIds: pager.order
    readonly property var pinned: tray ? tray.pinned : []
    // resident bar items from our cards (daozai src/bar_layout.rs:22): battery from the stat/OSD card, else hidden
    readonly property var batteryCard: cards.find(c => c && (c.provider === "battery" || c.id === "battery") && c.progress >= 0) || null
    readonly property var quotaCards: cards.filter(c => c && Island.template(c) === "quota" && c.progress >= 0)
    readonly property var musicCard: cards.find(c => c && Island.template(c) === "media") || null
    // the resident bar's settings (config general, settings 页面管理): an item is on unless its switch is false
    readonly property var general: hub && hub.general ? hub.general : ({})
    function showItem(key) { return general[key] !== false }
    // a page with no pages.enabled entry is on, except 置物架 (Config::pageOnByDefault, 设置 › 页面管理)
    function pageOn(key) {
        const v = hub && hub.pagesEnabled ? hub.pagesEnabled[key] : undefined
        return v === undefined ? key !== "shelf" : v !== false
    }
    readonly property bool shelfOn: pageOn("shelf")
    // AI quota: one ring per account of the quota card(s), remaining per window (daozai src/quota_ui.rs ring)
    readonly property var quotaRings: {
        const out = []
        for (const c of quotaCards)
            for (const it of (c.items || []))
                if (it && it.windows && it.windows.length)
                    out.push({ provider: String(it.provider || it.id || "").toLowerCase(), icon: it.icon || "",
                               remaining: it.windows.map(w => Math.max(0, Math.min(100, (1 - (w.used || 0)) * 100))) })
        return out
    }
    // focus (agenda provider's timer card): the countdown runs on from the seconds the card last said
    readonly property var timerCard: cards.find(c => c && c.provider === "agenda" && String(c.id).startsWith("agenda/focus") && c.active
                                                  && c.detail && c.detail.leftSec >= 0) || null
    property real focusStamp: Date.now()
    readonly property int focusLeftSec: timerCard ? timerCard.detail.leftSec : -1
    onFocusLeftSecChanged: focusStamp = Date.now()
    property real nowMs: Date.now()
    // the focus countdown's second hand: runs only while a focus timer card is live
    Timer { interval: 1000; running: !!root.timerCard; repeat: true; triggeredOnStart: true; onTriggered: root.nowMs = Date.now() }
    readonly property real focusLeft: timerCard ? Math.max(0, focusLeftSec - (nowMs - focusStamp) / 1000) : -1
    readonly property bool focusRest: !!timerCard && timerCard.detail.phase !== "work"
    readonly property real focusTotal: timerCard ? 60 * (focusRest ? (timerCard.detail.breakMin || 5) : (timerCard.detail.totalMin || timerCard.detail.workMin || 25)) : 0
    // the bell: 4.5 s after a new unread notification (daozai src/extras.rs:742, app.rs:3133 notification_bell)
    readonly property int unread: {
        let n = 0
        for (const c of cards)
            if (c && c.kind === "notify" && c.provider === "notify")
                n += parseInt(c.value) || 0
        return n
    }
    property int lastUnread: -1
    property real bellAt: 0
    property bool bellOn: false
    onUnreadChanged: {
        if (lastUnread >= 0 && unread > lastUnread && pageOn("mail")) { bellAt = Date.now(); bellOn = true; bellTimer.restart() }
        lastUnread = unread
    }
    Timer { id: bellTimer; interval: 4500; onTriggered: root.bellOn = false }
    readonly property var perfCard: cards.find(c => c && c.provider === "top" && c.detail && c.detail.cpu !== undefined) || null
    // wireless: the devices page's card; the lowest batteries first, at most two (settings: 最多两台)
    readonly property var wirelessDevices: {
        const c = cards.find(x => x && (x.kind === "wireless" || x.kind === "bluetooth") && x.detail && x.detail.devices)
        if (!c)
            return []
        // bluetooth_ui.rs wireless_resident_eligible: connected with a battery reading (no history, no unknowns)
        return c.detail.devices.filter(d => d && d.connected !== false && d.battery >= 0).sort((a, b) => (a.battery >= 0 ? a.battery : 999) - (b.battery >= 0 ? b.battery : 999)).slice(0, 2)
    }
    // config.json weather.pill: the cached weather (glyph + temperature) beside the hint's clock and in the idle pill
    readonly property var weatherPill: {
        const c = cardById["weather/now"]
        return c && c.detail && c.detail.pill && c.value ? c : null
    }
    // 岛仔's icon kind for the pill (weather.rs kind(code, day)); a card without a code falls back to its glyph
    readonly property string weatherKind: {
        const n = weatherPill && weatherPill.detail && weatherPill.detail.now
        if (n && n.code !== undefined && n.code !== null)
            return DzWeather.kind(n.code, n.day !== undefined ? !!n.day : !/moon/.test(weatherPill.icon || ""))
        return DzWeather.kindOfGlyph(weatherPill ? weatherPill.icon : "")
    }

    readonly property bool hinting: forcedState === "" && mode !== "expanded" && !focusCard && !main && introHint
    readonly property string shown: forcedState !== "" ? forcedState : focusCard ? "focus"
                                  : mode === "expanded" ? "expanded" : dropping ? "drop"
                                  : bannerCard ? "banner" : main ? "compact" : hinting ? "hint" : "idle"
    readonly property bool open: shown === "expanded" || shown === "focus"
    readonly property bool expanded: open
    // the providers that only read while the island is open (net rate, proxy traffic, backups, stats) start as the
    // pointer arrives, so their cards are in before the pages lock at opening (C++ folds this into Hub.setExpanded)
    readonly property bool warm: open || closing || holdTimer.running
    // the pages are created and laid out (pagesReady) before the shape starts growing, so the morph heads for
    // the final height from its first frame instead of re-targeting when the page's layout settles
    property bool pagesLoaded: false
    property bool pagesReady: false
    readonly property bool bigShape: open && pagesReady
    readonly property bool split: settings.splitBubble === true && shown === "compact" && !!second
    // opening from / closing to 岛仔's resident bar (not from a live activity's pill): the pill → top bar morph runs
    readonly property bool barMorph: pinned.length === 0 && !main && (shown === "expanded" || (shown === "idle" && closing))
    readonly property bool morphActive: springs && barMorph && (open ? shell.morphing || shell.progress < 0.999 : closing)
    readonly property bool hiddenIdle: shown === "idle" && !alwaysShowPill && pinned.length === 0
    // full size from the moment the pointer arrives (the surface is ready before the shape grows) until the shape
    // is back at pill size; the small surface is the panel strip, which holds every pill-sized morph (hint, compact,
    // idle, the bubble)
    readonly property bool wantLarge: open || closing || menu.opened || hover.inside || dropping || shown === "banner"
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
        : msgAppear > 0.02 || leftAppear > 0.02 ? railsRect()
        : Qt.rect(shell.x, 0, shell.width, shell.y + Math.max(shell.height, open ? openPeakH : 0))

    // the open island with the side rails that are showing
    function railsRect() {
        let x0 = shell.x, x1 = shell.x + shell.width, y1 = shell.y + Math.max(shell.height, open ? openPeakH : 0)
        for (const r of [msgAppear > 0.02 ? msgRail : null, leftAppear > 0.02 ? leftRail : null])
            if (r) {
                x0 = Math.min(x0, r.x)
                x1 = Math.max(x1, r.x + r.width)
                y1 = Math.max(y1, r.y + r.height)
            }
        return Qt.rect(x0, 0, x1 - x0, y1)
    }
    implicitWidth: 700 // screen_manager.h kIslandWidth: the widest page (640) + room for the tray menu
    implicitHeight: 640

    // id "": the page pager opens on (the pinned one, the user's last pick, or what the pill shows)
    function expandTo(id) {
        mode = "expanded"
        if (id !== "")
            pager.choose(id)
    }
    function act(card, actionId) {
        if (interrupt && card.id === interrupt.id)
            controller.act(actionId)
        else
            hub.activate(card.id, actionId)
    }
    // collapse: the shape shrinks at once (bigShape false) while the content fades with it, then the content goes
    onOpenChanged: {
        openPeakH = 0
        if (open) {
            pager.setOpen(true)
            closing = false
            openPages()
        } else {
            // 岛仔 collapses at once on its critically damped CLOSE spring; the content fades with the progress
            // (reveal) on the way, and the pages go once the shape is back at rest size (daozai src/app.rs:5464-5478)
            pagesReady = false
            if (expandedLoader.item && shell.moving()) {
                closing = true
            } else {
                pagesLoaded = false
                pager.setOpen(false)
            }
        }
    }
    // the pages stay locked until the content has faded and the shape is back at pill size
    onClosingChanged: if (!closing && !open) pager.setOpen(false)
    function openPages() {
        const t0 = settings.frameLog && !pagesLoaded ? Date.now() : 0
        pagesLoaded = true // synchronous Loader: the item exists on the next line
        if (t0) // HX_ISLAND_FRAMELOG: what creating the expanded view costs the GUI thread
            console.info("[page] built in", Date.now() - t0, "ms")
        if (expandedLoader.item)
            expandedLoader.item.settle()
        pagesReady = true
    }
    Connections {
        target: shell
        function onMorphingChanged() {
            if (!shell.morphing && root.closing) {
                root.closing = false
                root.pagesLoaded = root.open // the pages go only once the shape is back at rest size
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
        hintTime = Qt.formatTime(new Date(), "hh:mm")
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

    // hover dwell (意图缓冲) and leave delay, 岛仔's: hover_delay by 展开速度, LEAVE_DELAY 0.12 s (daozai src/app.rs:112, 5444-5466)
    Timer { id: holdTimer; interval: Math.max(1, root.hoverDelayMs); onTriggered: root.expandTo("") }
    Timer { id: leaveTimer; interval: Math.round(A.LEAVE_DELAY * 1000); onTriggered: if (!menu.opened && !root.held) root.mode = "rest" }
    // after a drop the pointer may not move again over the island: collapse unless it is there
    Timer { id: afterDrop; interval: 1800; onTriggered: if (!hover.inside && !root.held && root.mode === "expanded") root.mode = "rest" }
    Timer { id: menuLeaveTimer; interval: 1200; onTriggered: menu.close() }
    onShownChanged: if (shown !== "expanded" && menu.opened) menu.close()

    // as wide as what it says, 120..340: the label takes what the face and the live part leave, and elides
    readonly property int compactW: notice ? osdPill.implicitWidth : Math.max(Dz.kBAR_W, Math.min(Dz.kLYRIC_BAR_W, 7 + lead.implicitWidth + 8 + label.naturalWidth
                                                           + (trail.implicitWidth > 0 ? 10 + trail.implicitWidth : 0) + 12))
    readonly property int hintW: hintRow.implicitWidth + 26
    readonly property int idleW: pinned.length ? Math.max(Dz.kBAR_MIN_W, 40 + pinned.length * 26) : Math.ceil(residentBar.implicitWidth + msgStackW) // resident bar width, min 96 (daozai src/bar_layout.rs), + the unread logos
    readonly property int idleH: Dz.kBAR_H // daozai src/app.rs:58
    readonly property real openH: expandedLoader.item ? expandedLoader.item.implicitHeight : 200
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
    // 音乐 > 氛围光 (music.ambient.*, live from the settings window): "glow" is the three-colour halo below; the
    // default "ring" (圆环频谱) and the other styles are AmbientLight around the outline, or AmbientEdges on the
    // screen's edges / bottom
    property QtObject prefs: null
    // 消息 (WeChat / QQ): the `messengers` provider (src/providers/messengers_provider.h, docs/messengers.md), null in an
    // ISLAND_FAKE_HUB build. Logos are 岛仔's bundled assets (MessengerIcon), never instance.icon (image://appicon)
    property QtObject messengers: null
    readonly property var msgInstances: messengers && messengers.instances ? messengers.instances : []
    // raise exactly that instance's window (the provider refuses with two or more accounts and no tray icon)
    function activateMessenger(id) {
        if (messengers)
            messengers.activate(id)
    }
    readonly property bool msgRailOn: pref("messenger.rail", true)        // 消息与提示 › 展开后显示账号栏
    readonly property bool msgLightOn: pref("messenger.edge_light", true) // 消息与提示 › 来消息时岛边亮起
    // the collapsed unread logos join the resident bar's body on its right (daozai bar_parts: body = panel ∪ badge)
    readonly property bool msgStackShown: (shown === "idle" || barMorph) && pinned.length === 0 && !hiddenIdle
    readonly property real msgStackW: msgStackShown ? msgStack.implicitWidth : 0
    // 岛仔's messenger_appear: the rail beside the open page fades in from .7 of the open progress
    readonly property real msgAppear: (shown === "expanded" || closing) && msgRailOn && msgInstances.length > 0
                                      ? A.smoothstep(0, 1, Math.max(0, Math.min(1, (shell.progress - 0.7) / 0.3))) : 0
    // the left rail (设置 › 外观 › 左侧栏, left_rail.mode / left_rail.widgets): the mirror of the message rail, on the
    // same open progress. 运行中的程序 reads `windows` (src/core/window_tasks.h), null in an ISLAND_FAKE_HUB build
    property QtObject windows: null
    property string leftRailForced: "" // shots: switcher | widgets | off
    readonly property string leftRailMode: leftRailForced !== "" ? leftRailForced : String(pref("left_rail.mode", "switcher"))
    property var leftWidgetsForced: null // shots: the tiles
    readonly property var leftWidgetKeys: leftWidgetsForced || pref("left_rail.widgets", ["cpu", "net", "battery"]) || []
    readonly property var winList: windows && windows.windows ? windows.windows : []
    readonly property var leftTiles: leftRailMode !== "widgets" ? [] : leftWidgetKeys.map(k => root.leftTile(String(k))).filter(t => !!t)
    readonly property var leftEntries: leftRailMode === "widgets" ? leftTiles : leftRailMode === "switcher" ? winList : []
    // x of the rail's left edge: UNREAD_GAP 8 left of the open page; only while the message rail stays on the right
    readonly property real leftRailX: width / 2 - pageWS.pos / 2 - 8 - leftRail.fullW
    readonly property bool leftRailFits: leftRailX >= 0 && (msgAppear <= 0.02 || msgRailX > width / 2)
    readonly property real leftAppear: (shown === "expanded" || closing) && leftRailMode !== "off" && leftEntries.length > 0 && leftRailFits
                                       ? A.smoothstep(0, 1, Math.max(0, Math.min(1, (shell.progress - 0.7) / 0.3))) : 0
    function activateWindow(id) {
        if (windows)
            windows.activate(id)
    }
    // rates like "1.2 MB/s" to "1.2M" for a 60 px tile
    function shortRate(r) { return String(r || "").replace(/\s*([KMGT]?)i?B\/s$/i, "$1").replace(/^0(\.0)?$/, "0") }
    // one data tile of the left rail from the island's cards (the resident bar's and the pages' providers); null
    // while that provider has nothing to show
    function leftTile(k) {
        if (k === "cpu" && perfCard)
            return { key: k, label: "CPU", value: perfCard.detail.cpu >= 0 ? perfCard.detail.cpu + "%" : "–",
                     sub: perfCard.detail.mem >= 0 ? "内存 " + perfCard.detail.mem + "%" : "" }
        if (k === "net") {
            const c = cardById["net/total"]
            return c && c.detail ? { key: k, label: "网速", value: "↓" + shortRate(c.detail.down), sub: "↑" + shortRate(c.detail.up) } : null
        }
        if (k === "battery" && batteryCard) {
            const pct = Math.round(batteryCard.progress * 100)
            return { key: k, label: "电量", value: pct + "%", sub: batteryCard.detail && batteryCard.detail.charging ? "充电中" : "" }
        }
        if (k === "weather" && weatherPill)
            return { key: k, label: "天气", value: String(weatherPill.value), sub: String(weatherPill.title || "") }
        if (k === "agenda") {
            const c = cards.find(x => x && x.provider === "agenda" && x.kind === "agenda")
            if (!c || !c.value)
                return null
            const v = String(c.value), sp = v.indexOf(" ")
            return { key: k, label: "日程", value: sp > 0 ? v.slice(0, sp) : v, sub: sp > 0 ? v.slice(sp + 1) : "" }
        }
        if (k === "quota" && quotaRings.length) {
            const q = quotaRings[0]
            return { key: k, label: "额度", value: Math.round(Math.min.apply(null, q.remaining)) + "%", sub: q.provider }
        }
        return null
    }
    function pref(key, fallback) {
        if (!prefs)
            return fallback
        void prefs.revision
        const v = prefs.value(key)
        return v === undefined || v === null ? fallback : v
    }
    readonly property bool ambientOn: pref("music.ambient.enabled", true)
    readonly property string ambientPlace: pref("music.ambient.placement", "island")
    readonly property string ambientStyle: pref("music.ambient.style", "ring")
    readonly property real ambientIntensity: pref("music.ambient.intensity", 0.7)
    readonly property string ambientScreen: Screen.name // the edge strips go on this island's screen
    readonly property size ambientScreenSize: Qt.size(Screen.width, Screen.height)
    readonly property var ambientColors: {
        const src = pref("music.ambient.color", "art")
        if (src === "custom")
            return [pref("music.ambient.custom_color", "#8b6cff"), pref("music.ambient.custom_color", "#8b6cff"), pref("music.ambient.custom_color", "#8b6cff")]
        const art = src === "art" && glowCard && root.palette ? root.palette.colors(glowCard.icon || "") : []
        const accent = Theme.brand.toString()
        return art.length >= 3 ? art : [accent, Qt.lighter(accent, 1.3).toString(), Qt.darker(accent, 1.2).toString()]
    }
    AmbientLight {
        z: -2
        anchors.fill: parent
        on: root.ambientOn && root.ambientPlace === "island" && root.ambientStyle !== "glow"
        card: on ? root.glowCard : null
        audio: root.audio
        style: root.ambientStyle
        intensity: root.ambientIntensity
        colors: root.ambientColors
        track: "island"
        islandBox: Qt.rect(shell.x, shell.y, shell.width, shell.height)
        progress: outline.progress
        pill: root.capsule
        reach: Math.max(4, Math.min(15, root.height - shell.y - shell.height - 1)) // daozai message_light.rs REACH
    }
    // loaded only when wanted: its strips are layer-shell windows (HxIsland.Ambient, registered by the app)
    Loader {
        active: root.ambientOn && (root.ambientPlace === "edges" || root.ambientPlace === "bottom")
        source: "AmbientEdges.qml"
        onLoaded: item.host = root
    }
    AmbientGlow {
        z: -2
        shape: shell
        card: root.ambientOn && root.ambientPlace === "island" && root.ambientStyle === "glow" ? root.glowCard : null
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

    // the island's silhouette: 岛仔's one closed outline (刘海 shoulders, walls, bottom corners; daozai src/shape.rs),
    // shaped continuously by the open progress and drawn under the shell's content. The shell only springs the size
    // and holds the content; it paints nothing itself
    readonly property color bodyFill: root.shown === "focus" && Island.highRisk(root.focusCard) ? "#1e0507" : "#000000"
    DzOutline {
        id: outline
        objectName: "islandOutline"
        anchors.fill: parent
        z: -0.5
        visible: shell.visible
        opacity: shell.opacity
        shapeX: shell.x; shapeY: shell.y; shapeW: shell.width; shapeH: shell.height
        // progress 0: the collapsed height it returns to (the resident bar, or the pill of a live activity)
        restH: root.shown === "compact" || root.shown === "hint" || (root.open && root.main) ? root.pillH : root.idleH
        // page_height's spring, as 岛仔's progress() reads it; the notification banner grows to its own height
        pageH: root.shown === "banner" ? notifyBanner.implicitHeight : pageHS.pos
        pageW: pageWS.pos
        pill: root.capsule // 岛仔's 胶囊: off the top edge, round all round, no shoulders
        fill: root.bodyFill
        Behavior on fill { ColorAnimation { duration: Theme.durBase } }
    }
    // 岛仔's 消息「沿光」 (daozai src/message_light.rs): when a WeChat / QQ message arrives while the island is not open,
    // two beams run from the bottom's middle along the outline to the screen's edge, in the app's colour. A mesh built
    // on the render thread from the outline and the time (src/ui/message_light.cpp): no Canvas, no per-frame QML
    readonly property var msgShapeParams: outline.params
    readonly property real msgFeather: outline.feather
    function pillOutline(x, y, w, h, radius) { // message_light.rs pill_outline: from the top's middle, clockwise
        const r = Math.max(0, Math.min(radius, w / 2, h / 2))
        const pts = [{ x: x + w / 2, y: y }]
        const corners = [[x + w - r, y + r, -Math.PI / 2], [x + w - r, y + h - r, 0], [x + r, y + h - r, Math.PI / 2], [x + r, y + r, Math.PI]]
        for (const c of corners)
            for (let i = 0; i <= 12; ++i) {
                const a = c[2] + Math.PI / 2 * i / 12
                pts.push({ x: c[0] + Math.cos(a) * r, y: c[1] + Math.sin(a) * r })
            }
        pts.push({ x: x + w / 2, y: y })
        return pts
    }
    MessageLight {
        id: msgLight
        objectName: "messageLight"
        anchors.fill: parent
        z: -0.4 // over the body (the core is drawn just inside the outline), under the content
        visible: root.msgLightOn && shell.visible
        property bool still: false // shots: one frozen frame (freezeAt)
        outline: !(active || still) ? []
                 : root.capsule ? root.pillOutline(shell.x, shell.y, shell.width, shell.height, root.msgShapeParams.radius)
                 : DzShape.outline(DzShape.sections(shell.x, shell.y, shell.x + shell.width, shell.y + shell.height,
                                                    root.msgShapeParams.flare, root.msgShapeParams.flareH, root.msgShapeParams.radius))
        flareH: root.capsule ? 0 : root.msgShapeParams.flareH
        fade: 1 - A.smoothstep(0, 0.4, Math.max(0, shell.progress)) // fades out as the island opens
        feather: root.msgFeather
        moving: !Theme.reducedMotion
    }
    Connections {
        target: root.messengers
        ignoreUnknownSignals: true
        function onArrived(id, app) {
            if (root.msgLightOn && !root.open && root.forcedState === "")
                msgLight.play(app)
        }
    }
    // the account rail beside the open island (daozai messenger_badge_rect): UNREAD_GAP 8 right of the open page (left
    // when that would leave the surface), 8 down from the notch's top edge; its body is the island's, round all round
    readonly property real msgRailX: {
        const right = width / 2 + pageWS.pos / 2 + 8
        return right + 40 <= width ? right : width / 2 - pageWS.pos / 2 - 8 - 40
    }
    // a side rail's black body: the island's own (DzOutline, its shadow on the GPU path), round all round, growing
    // out of the rail's centre with its appear
    component RailBody: DzOutline {
        required property Item rail
        required property real appear
        anchors.fill: parent
        z: -0.5
        visible: appear > 0.02
        opacity: appear
        shapeX: rail.x + rail.width * (1 - appear) / 2
        shapeY: rail.y + rail.height * (1 - appear) / 2
        shapeW: Math.max(1, rail.width * appear)
        shapeH: Math.max(1, rail.height * appear)
        restH: 0
        pageH: shapeH
        pill: true
        fill: root.bodyFill
    }
    RailBody { id: railBody; objectName: "messengerRailBody"; rail: msgRail; appear: root.msgAppear }
    MessengerRail {
        id: msgRail
        objectName: "messengerRail"
        visible: root.msgAppear > 0.02
        x: root.msgRailX
        y: shell.y + (root.capsule ? 0 : gap) // unread_top_inset: the notch only
        instances: root.msgInstances
        pageH: pageHS.pos + (root.capsule ? gap : 0)
        appear: root.msgAppear
        onActivateId: id => root.activateMessenger(id)
    }
    // the mirror on the left: 运行中的程序 or the picked data tiles (LeftRail), same gap, top, body and spring
    RailBody { id: leftRailBody; objectName: "leftRailBody"; rail: leftRail; appear: root.leftAppear }
    LeftRail {
        id: leftRail
        objectName: "leftRail"
        visible: root.leftAppear > 0.02
        x: root.leftRailX
        y: shell.y + (root.capsule ? 0 : gap)
        mode: root.leftRailMode
        windows: root.winList
        tiles: root.leftTiles
        pageH: pageHS.pos + (root.capsule ? gap : 0)
        appear: root.leftAppear
        onActivateWindow: id => root.activateWindow(id)
    }
    // the shape's size on 岛仔's springs (daozai src/app.rs:1351-1354, 5419-5530): w/h open on OPEN_W/OPEN_H (x rate^2),
    // swell on SWELL_K while the pointer dwells, close on the critically damped CLOSE; page_height / page_width spring
    // to the open page's size, and the open progress p = (h - rest) / (page_height - rest) drives the outline's
    // shoulders and radius (DzOutline) and the content's reveal. Each spring steps on the frame time while unsettled
    readonly property real restW: root.shown === "banner" ? notifyBanner.implicitWidth : root.shown === "drop" ? root.dropW : root.shown === "compact" ? root.compactW : root.shown === "hint" ? root.hintW : root.idleW
    readonly property real restH: root.shown === "banner" ? notifyBanner.implicitHeight : root.shown === "drop" ? root.dropH : root.shown === "compact" || root.shown === "hint" ? root.pillH : root.idleH
    readonly property bool swelling: !root.open && holdTimer.running && hover.inside // 悬停微胀 (daozai src/app.rs:5453-5462)
    readonly property real rate2: root.motionRate * root.motionRate
    // reduced motion, and the still shots (forcedState), land on the target at once
    readonly property bool springs: !Theme.reducedMotion && root.forcedState === ""
    DzSpring { // page_height (OPEN_H)
        id: pageHS
        onRunningChanged: Qt.callLater(shell.syncMorphing)
        enabled: root.springs
        target: expandedLoader.item ? root.openH : Dz.kPH
        stiffness: A.OPEN_H[0] * root.rate2; zeta: A.OPEN_H[1]
    }
    // the open page's width: 419 unless the page declares a wider pageWidth (ExpandedView.implicitWidth)
    readonly property real openW: expandedLoader.item ? expandedLoader.item.implicitWidth : Dz.kPW
    DzSpring { // page_width (OPEN_W); 419 unless a page is wider
        id: pageWS
        onRunningChanged: Qt.callLater(shell.syncMorphing)
        enabled: root.springs
        target: root.openW
        stiffness: A.OPEN_W[0] * root.rate2; zeta: A.OPEN_W[1]
    }
    DzSpring { // w
        id: wS
        onRunningChanged: Qt.callLater(shell.syncMorphing)
        enabled: root.springs
        target: root.bigShape ? pageWS.target : root.swelling ? root.restW * A.SWELL[0] : root.restW
        stiffness: root.bigShape ? A.OPEN_W[0] * root.rate2 : root.swelling ? A.SWELL_K[0] : A.CLOSE[0]
        zeta: root.bigShape ? A.OPEN_W[1] : root.swelling ? A.SWELL_K[1] : A.CLOSE[1]
        floor: root.open ? NaN : root.restW
    }
    DzSpring { // h: open, it heads for page_height's target
        id: hS
        onRunningChanged: Qt.callLater(shell.syncMorphing)
        enabled: root.springs
        target: root.bigShape ? pageHS.target : root.swelling ? root.restH * A.SWELL[1] : root.restH
        stiffness: root.bigShape ? A.OPEN_H[0] * root.rate2 : root.swelling ? A.SWELL_K[0] : A.CLOSE[0]
        zeta: root.bigShape ? A.OPEN_H[1] : root.swelling ? A.SWELL_K[1] : A.CLOSE[1]
        floor: root.open ? NaN : root.restH
    }
    Item {
        id: shell
        objectName: "islandShell" // HX_ISLAND_FRAMELOG reads its size per frame (surface_window.cpp)
        anchors.horizontalCenter: parent.horizontalCenter
        // 刘海: hangs from the screen's top edge in every state (daozai src/side_dock.rs island_rect: gap 0 for the
        // notch). 胶囊 (pillTop > 0): centred on the panel strip while pill sized, then pinned so it grows downward
        y: !root.capsule ? 0 : Math.max(root.pad, root.pad + (root.pillH - height) / 2)
        // fades away into idle instead of vanishing; fades in from the small pill it then grows out of
        opacity: root.hiddenIdle && !root.closing ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Theme.durBase } }
        visible: opacity > 0
        readonly property real targetWidth: wS.target
        readonly property real targetHeight: hS.target
        // in motion: set after the frame's bindings settle (callLater), so the clip and the close sequence that read
        // it never feed back into the springs inside one change (a QML binding loop through the page's layout)
        property bool morphing: false
        function moving() { return wS.running || hS.running || pageHS.running }
        function syncMorphing() { morphing = moving() }
        // 0 = rest, 1 = the open page (a little over 1 while it overshoots), daozai src/app.rs:3303-3312
        readonly property real progress: (hS.pos - root.restH) / Math.max(1, pageHS.pos - root.restH)
        width: wS.pos
        height: hS.pos
        clip: morphing // 岛仔 clips the content to the panel; a settled island draws nothing extra
        onHeightChanged: if (root.open) root.openPeakH = Math.max(root.openPeakH, height)

        TapHandler {
            enabled: root.forcedState === "" && !root.open && root.shown !== "banner"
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
        ResidentBar { // idle: 岛仔's resident bar (常驻态), its items in their order (daozai src/bar_layout.rs, app.rs:5700)
            id: residentBar
            objectName: "residentBar"
            visible: (root.shown === "idle" || root.barMorph) && root.pinned.length === 0 && opacity > 0.001
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.horizontalCenterOffset: -root.msgStackW / 2 // the unread logos take the body's right end
            y: (root.idleH - height) / 2 // stays in the top band while the shape grows (岛仔 draws it at y 0..30)
            width: implicitWidth
            animate: visible && !root.hiddenIdle
            // while the island opens from / closes to the bar: its items fade as 1 - smoothstep(0, .22, p), the battery
            // and the clock travel to the top bar in morphLayer (daozai src/app.rs:5700-5760)
            opacity: root.barMorph || root.closing ? 1 - A.smoothstep(0, 0.22, Math.max(0, shell.progress)) : 1
            handOff: root.morphActive
            order: root.general.resident_order || []
            battery: root.showItem("show_battery") && root.batteryCard
                     ? { pct: Math.round(root.batteryCard.progress * 100), charging: !!(root.batteryCard.detail && root.batteryCard.detail.charging) } : null
            pet: root.general.pet === true // 吉祥物 not done on Linux (BASELINE §5): off unless set (#54 u1)
            clock: root.showItem("show_clock") ? root.clockNow : ""
            weather: root.showItem("show_weather") && root.weatherPill ? { icon: root.weatherPill.icon, kind: root.weatherKind, text: root.weatherPill.value, stale: !!(root.weatherPill.detail && root.weatherPill.detail.failed) } : null
            quotas: root.showItem("show_quota") && !root.bellOn ? root.quotaRings : []
            music: root.musicCard && !root.bellOn ? { playing: !!root.musicCard.active } : null
            timer: root.focusLeft >= 0 ? { left: root.focusLeft, total: root.focusTotal, rest: root.focusRest } : null
            bell: root.bellOn
            bellAt: root.bellAt
            performance: root.showItem("show_performance") && root.pageOn("performance") && root.perfCard
                         ? { cpu: root.perfCard.detail.cpu, gpu: -1, mem: root.perfCard.detail.mem } : null
            wireless: root.showItem("show_wireless") && root.pageOn("wireless") ? root.wirelessDevices : []
        }
        MessengerStack { // idle: WeChat / QQ with unread messages, a red dot each (daozai draw_unread_stack)
            id: msgStack
            objectName: "messengerStack"
            instances: root.msgInstances
            visible: root.msgStackShown && implicitWidth > 0 && stackScale > 0.02
            // messenger_stack_appear: shrinks into its top-left corner as the island opens
            readonly property real stackScale: 1 - A.smoothstep(0.04, 0.30, Math.max(0, shell.progress))
            x: residentBar.x + residentBar.width
            y: residentBar.y
            scale: stackScale
            opacity: stackScale
            transformOrigin: Item.TopLeft
            onActivate: id => root.activateMessenger(id)
            onReveal: root.expandTo("")
        }
        Row { // hint: what this is, when nothing is live
            id: hintRow
            visible: root.shown === "hint" && !root.closing
            onVisibleChanged: if (visible) root.fadeIn(hintRow)
            anchors.verticalCenter: parent.verticalCenter
            x: 8
            spacing: 8
            Text { text: "灵动岛"; color: "#ffffff"; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
            Text { text: root.hintTime; color: Qt.rgba(1, 1, 1, 0.55); font.pixelSize: Theme.fontSmall; font.features: { "tnum": 1 }; anchors.verticalCenter: parent.verticalCenter }
            WeatherIcon { visible: !!root.weatherPill; kind: root.weatherKind; size: 15; anchors.verticalCenter: parent.verticalCenter }
            Text { visible: !!root.weatherPill; text: root.weatherPill ? root.weatherPill.value : ""; color: Qt.rgba(1, 1, 1, 0.85); font.pixelSize: Theme.fontSmall; font.features: { "tnum": 1 }; anchors.verticalCenter: parent.verticalCenter }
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
        NotifyBanner { // banner: a desktop notification in full, the island grown down into it (notify_provider)
            id: notifyBanner
            visible: root.shown === "banner" && !root.closing
            onVisibleChanged: if (visible) root.fadeIn(notifyBanner)
            width: parent.width
            height: parent.height
            clip: true
            card: root.bannerCard
            running: root.forcedState === ""
            onAct: id => { if (root.hub && root.bannerCard) root.hub.activate(root.bannerCard.id, id) }
        }
        ShelfDropHint { // drop: the shelf's drop target
            id: dropHint
            objectName: "dropTarget"
            visible: root.shown === "drop" && !root.closing
            onVisibleChanged: if (visible) root.fadeIn(dropHint)
            anchors.centerIn: parent
        }
        Item { // pill → top bar: the battery ring and the clock ride one path between the resident slots and the top bar
            id: morphLayer
            objectName: "barMorph"
            anchors.fill: parent
            z: 3
            visible: root.morphActive
            readonly property var ev: expandedLoader.item
            readonly property real p: Math.max(0, shell.progress)
            readonly property real m: A.barMorph(p)
            readonly property real bk: A.lerp(1, 0.8, m)
            // start: the resident bar's slots (their springs' current x); end: ExpandedView's centre group
            readonly property real pbx: residentBar.x + residentBar.cx(DzBar.BATTERY)
            readonly property real pby: residentBar.y + 15
            readonly property real hbx: expandedLoader.x + (ev ? ev.headerGroupX + 8.5 : pbx)
            readonly property real hby: 18.6
            readonly property real pcx: residentBar.x + residentBar.cx(DzBar.CLOCK) - pillClock.width / 2
            readonly property real hcx: expandedLoader.x + (ev ? ev.headerClockX : pcx)
            DzBattery {
                visible: !!residentBar.battery && residentBar.on(DzBar.BATTERY)
                cx: A.lerp(morphLayer.pbx, morphLayer.hbx, morphLayer.m)
                cy: A.lerp(morphLayer.pby, morphLayer.hby, morphLayer.m)
                k: morphLayer.bk
                pct: residentBar.battery ? residentBar.battery.pct : -1
                charging: !!residentBar.battery && residentBar.battery.charging
            }
            // the clock: two sizes cross-fade along the same path instead of changing size per frame
            readonly property real clockX: A.lerp(pcx, hcx, m)
            readonly property real clockBase: A.lerp(residentBar.y + 21, 23, m)
            Text {
                id: pillClock
                visible: residentBar.clock !== ""
                text: residentBar.clock
                opacity: 1 - A.smoothstep(0.25, 0.6, morphLayer.m)
                x: morphLayer.clockX; y: morphLayer.clockBase - baselineOffset
                color: "#ffffff"; font.family: Dz.kFONT; font.pointSize: 15.5 * 0.75; font.weight: Font.Bold; font.features: { "tnum": 1 }
            }
            Text {
                text: morphLayer.ev ? morphLayer.ev.clockText : residentBar.clock
                opacity: A.smoothstep(0.35, 0.75, morphLayer.m)
                x: morphLayer.clockX; y: morphLayer.clockBase - 0.5 - baselineOffset
                color: "#ffffff"; font.family: Dz.kFONT; font.pointSize: 12.5 * 0.75; font.weight: Font.Bold; font.features: { "tnum": 1 }
            }
        }
        Loader {
            id: expandedLoader
            width: Math.max(420, root.openW)
            active: root.pagesLoaded // lazy: the pages exist only while open (and fading out)
            // 内容只随形体揭开: no scale, clipped to the panel, fades in from 50 % of the progress (daozai src/app.rs:4183)
            opacity: root.springs ? A.reveal(shell.progress, root.open) : 1
            sourceComponent: ExpandedView {
                hub: root.hub
                visiblePages: root.visiblePages
                tray: root.tray
                pageIds: root.pageIds
                cardById: root.cardById
                pageId: root.forcedPage !== "" ? root.forcedPage : root.pager.page
                pinnedId: root.pager.pinned
                focusCard: root.shown === "focus" ? root.focusCard : null
                focusBusy: root.leaving
                battery: residentBar.battery
                headerHandOff: root.morphActive
                headerReveal: expandedLoader.opacity
                onPageRequested: id => root.pager.choose(id)
                onPinRequested: id => id === root.pager.pinned ? root.pager.unpin() : root.pager.pin(id)
                onAct: (card, id) => root.act(card, id)
                onAnswer: (card, text) => root.hub.answer(card.id, text)
                onMenuRequested: (key, x, y) => root.openTrayMenu(key, x, y)
                // the gear: this page's tab of the settings window (daozai src/app.rs:6010-6030, PAGE_SETTINGS_TABS)
                onSettingsRequested: page => { if (root.hub) root.hub.activate("island", "settings:" + (page || "general")) }
            }
        }
        Rectangle { // dragging files over the open island
            anchors.fill: parent
            z: 2
            radius: outline.params.radius // parent is the shape's content item, which has no radius
            visible: root.dropping && root.open
            color: Qt.rgba(0, 0, 0, 0.86)
            ShelfDropHint { anchors.fill: parent; anchors.margins: 14; detail: false }
        }
    }

    // files dragged from another app onto the top edge (the idle strip is the hot zone): the drop target opens.
    // A drag out of the shelf itself is not taken back in. 置物架 off (the default): no drop zone at all, a drag
    // passes over the island to whatever is under it
    ShelfDropArea {
        id: dropZone
        objectName: "shelfDropZone"
        visible: root.shelfOn
        x: root.inputRect.x; y: root.inputRect.y; width: root.inputRect.width; height: root.inputRect.height
        enabled: root.shelfOn && root.forcedState === ""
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
                if (!root.open && root.hoverHoldMs > 0 && root.shown !== "banner") // a banner: the pointer pauses it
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
            if (!hover.inside && root.mode === "expanded")
                leaveTimer.restart()
        }
    }
}
