// ExpandedView: the inside of the expanded island, 520 x 176 (HX-Island#80 spec §1, §2, after 岛仔): the frame
// (PageNav: the top bar with the page's two-colour name, the date and time; the ‹ › discs; one dot per page) around
// ONE page laid out in the 440 x 110 content area. The pages are config `pages` (Hub.pages, at most 8, island.js
// pageDefs); every card belongs to one of them (island.js pageOf) and a page with no card shows its empty state.
// Arrows, the wheel, a sideways swipe or a dot flip pages, and the page slides in from that side. A transient
// activity (an approval, the voice input, a verification code, a reminder firing) is its own small island, as 岛仔's
// notices (ref reminder.png, the notice strips): no top bar, no two-colour name, no arrows, no dots, the island the
// transient page's own size (solo); the wheel or a swipe puts it aside for this opening and the frame comes back.
// In focus mode (an interrupt or an approval) the focused card is all there is until it is answered.
//   ExpandedView { hub: Hub; tray: trayModel; pageIds: pager.order; cardById: {...}; pageId: "mpris/x";
//                  pageKeys: Hub.pages; onPageRequested: id => ... }
// pageIds: the page ids, locked while open (PageFocus), "tray" for the drawer; pageId: the id to show, a card id,
// "tray" or "page:<key>" (a page with no card). Page components fill the content area they are given and may
// declare `titleParts` and `accent`; the frame draws everything else
import QtQuick
import HxUi

import "island.js" as Island

Item {
    id: root
    objectName: "expandedView"
    property QtObject hub
    property QtObject tray
    property list<string> pageIds: []
    property var cardById: ({})
    property string pageId: ""
    property string pinnedId: ""
    property var pageKeys: Island.pageKeysDefault
    property int battery: -1
    property bool hoverSwitch: false
    property var clockNow: null // shots: a fixed clock for the top bar
    property var focusCard: null     // non-null: focus mode
    property var transientCard: null // a live transient activity, shown over the page until flipped away
    property bool focusBusy: false   // the interrupt is leaving: actions are off
    // 保持展开 on the shelf / clip page, or a file being dragged out of the shelf: the island does not collapse when
    // the pointer leaves (IslandSurface.held). Reset each time the island opens
    property bool keepOpen: false
    property bool dragging: false
    signal pageRequested(string id)
    signal pinRequested(string id) // toggles: the pinned page unpins
    signal act(var card, string actionId)
    signal answer(var card, string text)
    signal menuRequested(string key, real sceneX, real sceneY)
    signal settingsRequested()

    // ---- geometry (spec §1, §4): the frame is fixed, the page never grows the island ----
    readonly property int frameW: 520
    readonly property int frameH: 176
    readonly property int contentX: 40
    readonly property int contentY: 38
    readonly property int contentW: 440
    readonly property int contentH: 110
    readonly property int dotsY: 163

    readonly property var keys: Island.pageKeys(pageKeys)
    // id -> page key as last seen while open: a card away for a moment keeps its stop (pageRing)
    property var knownKeys: ({})
    function learnKeys() {
        const m = Object.assign({}, knownKeys)
        for (const id of pageIds)
            if (cardById[id])
                m[id] = Island.pageOfId(id, cardById[id])
        knownKeys = m
    }
    onCardByIdChanged: learnKeys()
    onPageIdsChanged: learnKeys()
    Component.onCompleted: learnKeys()
    readonly property var ring: Island.pageRing(keys, pageIds, cardById, pageId, knownKeys)
    readonly property int index: {
        let i = ring.findIndex(e => e.id === pageId)
        if (i < 0) {
            const key = pageId === "" ? "" : cardById[pageId] ? Island.pageOfId(pageId, cardById[pageId])
                      : knownKeys[pageId] !== undefined ? knownKeys[pageId] : Island.pageOfId(pageId, null)
            i = ring.findIndex(e => e.key === key)
        }
        return Math.max(0, i)
    }
    readonly property var entry: index < ring.length ? ring[index] : null
    property string setAside: "" // the transient activity flipped away from, this opening
    readonly property var popCard: focusCard ? focusCard : transientCard && transientCard.id !== setAside ? transientCard : null
    readonly property bool popping: !!popCard
    readonly property string shownKey: entry ? entry.key : ""
    readonly property string shownId: popping ? "focus" : entry ? entry.id : ""
    readonly property var shownCards: popping ? [] : Island.pageCards(shownKey, pageIds, cardById)
    // a page whose card left while open keeps its last card (a stand-in) and its page item: the Loader below must not
    // drop to null and back between the card leaving and PageFocus moving to another page
    readonly property var liveCard: cardById[shownId] || null
    property var heldCard: null
    onLiveCardChanged: if (liveCard) heldCard = liveCard
    readonly property var card: popping ? popCard : liveCard || (heldCard && heldCard.id === shownId ? heldCard : null)
    readonly property string liveKind: shownId === "" ? "" : shownId === "tray" || shownId === "page:tray" ? "tray"
                                     : shownId.indexOf("page:") === 0 ? "empty" : Island.template(card)
    property string heldKind: ""
    onLiveKindChanged: if (liveKind !== "") heldKind = liveKind
    readonly property string kind: shownId === "" ? "" : liveKind || heldKind
    readonly property bool multi: !focusCard && ring.length > 1
    // a transient page shown on its own: the island is that page's size and the frame draws nothing
    readonly property bool solo: popping && !!pageItem && pageItem.isTransient === true
    readonly property real soloW: solo ? Math.ceil(pageItem.implicitWidth) : frameW
    readonly property real soloH: solo ? Math.min(380, Math.ceil(pageItem.implicitHeight)) : frameH

    // the title: the page's own, else the registry's; a transient activity names itself
    readonly property var def: Island.pageDefs[shownKey] || Island.pageDefs["stat"]
    // a page that has its own file (island.js pageDefs[key].file) is loaded from it for all of its stops, empty
    // included, and gets `card` (the stop's card, {} when none), `cards` (all of the page's cards), `hub` and `tray`
    readonly property string pageFile: !popping && def.file ? def.file : ""
    readonly property Item pageItem: content.item && content.item.objectName === "pageFileHost" ? content.item.item : content.item
    readonly property var popTitle: popping ? Island.transientTitle(popCard) : null
    readonly property var titleParts: popTitle ? popTitle.titleParts
                                    : pageItem && pageItem.titleParts !== undefined ? pageItem.titleParts : def.titleParts
    readonly property color accent: popTitle ? popTitle.accent
                                  : pageItem && pageItem.accent !== undefined ? pageItem.accent : def.accent
    readonly property bool playing: {
        for (const id of pageIds) {
            const c = cardById[id]
            if (c && Island.template(c) === "media" && c.active)
                return true
        }
        return false
    }

    // a page draws inside the 440 x 110 content area and the island stays 520 x 176. Until every page is redone for
    // it (the page lanes of HX-Island#80), a page or transient activity that still lays out taller grows the island
    // for itself, up to 380, and scrolls past that; a page that fits never moves the frame
    readonly property real bodyH: pageItem ? Math.ceil(pageItem.implicitHeight) : 0
    readonly property real pageH: Math.min(380 - frameH + contentH, Math.max(contentH, bodyH))
    implicitWidth: solo ? soloW : frameW
    implicitHeight: solo ? soloH : frameH - contentH + pageH

    // lay out the page now: layouts compute their implicit size at the next polish, so without this the island's
    // shape first grows towards a stale height and re-targets a frame later
    function settle() {
        const walk = (item, topDown) => {
            if (topDown)
                item.ensurePolished()
            for (let i = 0; i < item.children.length; ++i)
                walk(item.children[i], topDown)
            if (!topDown)
                item.ensurePolished()
        }
        for (let pass = 0; pass < 3; ++pass) {
            const before = implicitHeight
            walk(root, true)
            walk(root, false)
            if (implicitHeight === before)
                break
        }
    }
    function step(d) {
        if (!multi)
            return
        if (popping) { // flipping puts the transient activity aside and goes on from the page under it
            setAside = popCard.id
            return
        }
        pageRequested(ring[(index + d + ring.length) % ring.length].id)
    }
    function showKey(key) {
        if (popping && !focusCard)
            setAside = popCard.id
        if (key === shownKey)
            return
        const e = ring.find(x => x.key === key)
        if (e)
            pageRequested(e.id)
    }
    property int lastIndex: index
    onShownIdChanged: {
        slide.from = index === lastIndex ? 0 : index > lastIndex ? 32 : -32
        lastIndex = index
        body.contentY = 0
        if (!Theme.reducedMotion)
            swap.restart()
    }
    ParallelAnimation {
        id: swap
        OpacityAnimator { target: content; from: 0; to: 1; duration: 200; easing.type: Easing.OutQuad }
        NumberAnimation { id: slide; target: shift; property: "x"; to: 0; duration: 340; easing.type: Easing.OutCubic }
    }

    Flickable { // the content area: always clipped; an old page taller than it scrolls by drag
        id: body
        objectName: "pageBody"
        x: root.solo ? 0 : root.contentX
        y: root.solo ? 0 : root.contentY
        width: root.solo ? root.soloW : root.contentW
        height: root.solo ? root.soloH : root.pageH
        contentWidth: width
        contentHeight: content.height
        clip: true
        interactive: content.height > height + 0.5
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        Loader {
            id: content
            objectName: "pageContent"
            width: body.width
            height: Math.max(body.height, root.bodyH)
            transform: Translate { id: shift }
            sourceComponent: root.pageFile !== "" ? fileHost
                           : root.kind === "tray" ? trayPage : root.kind === "empty" ? emptyPage
                           : root.kind === "media" ? media
                           : root.kind === "proxy" ? proxy : root.kind === "approval" ? approval
                           : root.kind === "reminder" ? reminder : root.kind === "voice" ? voice
                           : root.kind === "progress" && root.card && root.card.provider === "agenda" ? focusRun
                           : root.kind === "weather" ? weather
                           : root.kind === "otp" ? otp
                           : root.kind === "quota" ? quota
                           : root.kind !== "" ? stat : null
        }
    }
    Rectangle { // where an old, taller page is scrolled to: a 2 px bar at the content area's right edge
        objectName: "pageScroll"
        visible: body.interactive
        x: root.contentX + root.contentW + 3
        y: body.y + body.visibleArea.yPosition * body.height
        width: 2
        height: Math.max(16, body.visibleArea.heightRatio * body.height)
        radius: 1
        color: Qt.rgba(1, 1, 1, 0.28)
    }

    PageNav {
        id: nav
        anchors.fill: parent
        visible: !root.solo
        titleParts: root.titleParts
        accent: root.accent
        keys: root.keys
        currentKey: root.popping ? "" : root.shownKey
        arrows: root.multi && !root.focusCard
        dots: !root.focusCard
        battery: root.battery
        playing: root.playing
        hoverSwitch: root.hoverSwitch
        fixedNow: root.clockNow
        contentY: root.contentY
        contentH: root.pageH
        dotsY: root.implicitHeight - (root.frameH - root.dotsY)
        onStep: d => root.step(d)
        onDotPressed: key => root.showKey(key)
        onSettingsPressed: root.settingsRequested()
    }

    WheelHandler { // one notch (or a touchpad's worth) flips one page; over the tray icons their handler takes it
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        property real acc: 0
        onWheel: event => {
            acc += Math.abs(event.angleDelta.x) > Math.abs(event.angleDelta.y) ? event.angleDelta.x : event.angleDelta.y
            if (Math.abs(acc) >= 120) {
                root.step(acc < 0 ? 1 : -1)
                acc = 0
            }
        }
    }
    DragHandler { // a sideways swipe on a touchpad or touch screen
        target: null
        xAxis.enabled: true
        yAxis.enabled: false
        onActiveChanged: if (!active && Math.abs(translation.x) > 60) root.step(translation.x < 0 ? 1 : -1)
    }
    Keys.onLeftPressed: root.step(-1)
    Keys.onRightPressed: root.step(1)

    Component {
        id: fileHost
        Loader {
            objectName: "pageFileHost"
            source: root.pageFile
            onLoaded: {
                const bind = (name, f) => { if (name in item) item[name] = Qt.binding(f) }
                bind("card", () => root.card || ({}))
                bind("cards", () => root.shownCards)
                bind("cardById", () => root.cardById)
                bind("hub", () => root.hub)
                bind("tray", () => root.tray)
                // 保持展开 and a file dragged out of the shelf hold the island open (the workbench page)
                bind("keepOpen", () => root.keepOpen)
                bind("clockNow", () => root.clockNow) // shots: the fixed clock the top bar reads
                if (item.keepOpenToggled)
                    item.keepOpenToggled.connect(() => root.keepOpen = !root.keepOpen)
                if (item.draggingChanged)
                    item.draggingChanged.connect(() => root.dragging = item.dragging)
            }
            Component.onDestruction: root.dragging = false
        }
    }
    Component {
        id: emptyPage
        Item {
            objectName: "emptyPage"
            Text {
                anchors.centerIn: parent
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: root.def.empty
                color: Island.style.dim
                font.pixelSize: Island.style.body
                elide: Text.ElideRight
            }
        }
    }
    Component { id: media; MediaPage { card: root.card || ({}); hub: root.hub } }
    Component { id: proxy; ProxyPage { card: root.card || ({}); hub: root.hub } }
    Component { id: voice; VoicePage { card: root.card || ({}); hub: root.hub } }
    Component { id: stat; StatPage { card: root.card || ({}); hub: root.hub } }
    Component { id: focusRun; FocusPage { card: root.card || ({}); hub: root.hub } }
    Component { id: weather; WeatherPage { card: root.card || ({}) } }
    Component { id: otp; OtpPage { card: root.card || ({}); hub: root.hub } }
    Component { id: quota; QuotaPage { card: root.card || ({}) } }
    Component {
        id: approval
        ApprovalPage {
            card: root.card || ({})
            busy: root.focusBusy
            onAct: id => root.act(root.card, id)
            onAnswer: text => root.answer(root.card, text)
        }
    }
    Component {
        id: reminder
        ReminderPage { card: root.card || ({}); busy: root.focusBusy; onAct: id => root.act(root.card, id) }
    }
    Component {
        id: trayPage
        TrayPage { tray: root.tray; onMenuRequested: (key, x, y) => root.menuRequested(key, x, y) }
    }
}
