// ExpandedView: the inside of the expanded island: a header row of app glyphs to jump between activities (and the
// tray drawer) with the clock and the pin at its right end, then ONE activity laid out at a time. The glyph row is also
// the page indicator (the shown page's glyph is white on a soft block that springs to the next one); more glyphs than
// fit scroll with the page shown. Wheel or swipe sideways switches and the page slides in from that side. A page
// taller than the frame allows scrolls inside it, clipped. In focus mode (an interrupt or an approval) only the
// focused card shows, with no row. The pin at the end of the row (or a right click / long press on a glyph) asks to
// keep that page: the island then always opens on it.
//   ExpandedView { hub: Hub; tray: trayModel; pageIds: pager.order; cardById: {...}; pageId: "mpris/x"; pinnedId: "";
//                  onPageRequested: id => ...; onPinRequested: id => ... }
// pageIds: the page ids, locked while open (PageFocus), "tray" for the drawer; cardById: id -> card. The glyph row is
// built from the ids alone, so a card update changes a glyph or the page's values in place and rebuilds nothing
import QtQuick
import HxUi

import "island.js" as Island
import "dzanim.js" as A

Item {
    id: root
    objectName: "expandedView"
    property QtObject hub
    // PageRegistry.visiblePages (page_registry.h): the pages that are on and have content; null: every page that is on
    property var visiblePages: null
    property QtObject tray
    property list<string> pageIds: []
    property var cardById: ({})
    property string pageId: ""
    property string pinnedId: ""
    property var focusCard: null   // non-null: focus mode
    property bool focusBusy: false // the interrupt is leaving: actions are off
    // 保持展开 on the shelf / clip page, or a file being dragged out of the shelf: the island does not collapse when
    // the pointer leaves (IslandSurface.held). Reset each time the island opens
    property bool keepOpen: false
    property bool dragging: false
    // the page ring: one entry per 岛仔 page in the page order (pages.order over 岛仔's default, island.js pagePos;
    // PageFocus sorts the same way),
    // a card-less page ("dz:<key>") shows its empty state; several cards on one page (邮箱 inbox + code, 置物架 shelf +
    // clips) are one page led by its primary card; 系统性能/工作台 stay off (daozai src/model.rs:575)
    function slotFor(id) { return Island.slotOf(id, cardById[id] || null) }
    // the page ring (island.js pageRing): the one list the pager, the arrows, the wheel and the dots walk
    readonly property var pagesOrder: hub && hub.pagesOrder ? hub.pagesOrder : null
    readonly property var ring: Island.pageRing(pageIds, cardById, hub && hub.pagesEnabled ? hub.pagesEnabled : null,
                                                pagesOrder, visiblePages)
    // pageId may be a secondary card of a page (the code card of 邮箱): it shows that page; a page gone: the nearest
    readonly property int index: Island.ringIndex(ring, pageId, cardById, pagesOrder)
    readonly property string shownId: focusCard ? "focus" : index < ring.length ? ring[index] : ""
    readonly property int shownSlot: focusCard ? 99 : slotFor(shownId)
    // the other cards on the shown page, by template (otp for 邮箱, clip for 置物架)
    function sideCard(kind) {
        for (const id of pageIds) {
            const c = cardById[id]
            if (c && Island.template(c) === kind)
                return c
        }
        return null
    }
    // HX 应用 (slot 12, 岛仔's 工作台): the owner's running HX apps with all their cards, whichever page each card feeds
    // read while their page exists (kept pages, below): a hidden page keeps the values it had when it was left
    readonly property var hxRows: keptSlots[12] ? Island.hxAppRows(Object.keys(cardById).map(k => cardById[k])) : []
    readonly property var otpCard: keptSlots[5] ? sideCard("otp") : null
    readonly property var clipCard: keptSlots[3] ? sideCard("clip") : null
    readonly property var shelfCard: keptSlots[3] ? sideCard("shelf") : null
    // the agenda provider's today card (agenda/today): 待办's todos, 健康's water, 日程's events and the idle 专注 timer
    // all live on it, whichever ring entry (a reminder, "dz:tasks") stands for those pages (#174: 待办 drew 0/0 and its
    // 添加 went nowhere, the page had no card)
    readonly property var agendaCard: keptSlots[1] || keptSlots[2] || keptSlots[4] || keptSlots[7] ? cardById["agenda/today"] || null : null // by id: with 日程 off it is in no page's entries
    // config.json general.hover_switch, live through the hub (the fixture hub has none: off)
    readonly property bool hoverSwitch: !!hub && hub.hoverSwitch === true
    // a page whose card left while open keeps its last card (a stand-in) and its page item: the Loader below must not
    // drop to null and back between the card leaving and PageFocus moving to another page
    readonly property var liveCard: cardById[shownId] || null
    property var heldCard: null
    onLiveCardChanged: if (liveCard) heldCard = liveCard
    readonly property var card: focusCard ? focusCard : liveCard || (heldCard && heldCard.id === shownId ? heldCard : null)
    readonly property string liveKind: shownId === "" ? "" : shownId === "tray" ? "tray" : Island.template(card)
    // the held kind is the shown page's own (its card left while open): a card-less page (dz:music after the tray)
    // must not take the kind of the page before it, or its key became "tray" and the tray page showed in its place
    property string heldKind: ""
    property string heldKindId: ""
    function holdKind() {
        if (liveKind !== "") {
            heldKind = liveKind
            heldKindId = shownId
        }
    }
    onLiveKindChanged: holdKind()
    readonly property string kind: shownId === "" ? "" : liveKind || (heldKindId === shownId ? heldKind : "")
    readonly property bool multi: !focusCard && ring.length > 1
    signal pageRequested(string id)
    signal pinRequested(string id) // toggles: the pinned page unpins
    signal act(var card, string actionId)
    signal answer(var card, string text)
    signal menuRequested(string key, real sceneX, real sceneY)

    // daozai src/app.rs:29; a page may be wider (its pageWidth, HX 应用 640): the frame's page_width follows it
    implicitWidth: Math.max(Dz.kPW, pageItem && pageItem.pageWidth > 0 ? pageItem.pageWidth : 0)
    // the frame (docs: HX-Home docs/island-design-vs-daozai.md): 420 wide, as tall as the page, between minH and
    // maxH; a taller page scrolls inside the body, which clips, so nothing a page draws ever leaves the island
    readonly property int padX: 0 // pages are 419 wide and lay out in 岛仔 panel coordinates
    readonly property int padTop: 0
    readonly property int padBottom: multi ? 14 : 8 // dots at panel_h - 7.2 (daozai src/app.rs:6243)
    readonly property int headerH: 36 // pages draw nothing above y 36 (ROUTE.md)
    readonly property int minH: Dz.kPH // daozai src/app.rs:30
    readonly property int maxH: 378 // daozai src/app.rs:73 WIN_H canvas (360 perf page + shadow)
    // a page sizes itself by implicitHeight, or (the 岛仔 page contract, ROUTE.md) by pageHeight / a fixed height: an
    // Item with only height: set has implicitHeight 0, and a 0-tall body hid the page (and its Shapes leaked out)
    readonly property real bodyH: {
        const it = root.pageItem
        if (!it)
            return 0
        const h = it.implicitHeight > 0 ? it.implicitHeight : it.pageHeight > 0 ? it.pageHeight : it.height
        return Math.ceil(h)
    }
    readonly property real bodyMax: maxH - padTop - (drawsUnderHeader ? 0 : headerH) - padBottom
    readonly property bool overflowing: bodyH > bodyMax + 0.5
    implicitHeight: Math.max(minH, padTop + (drawsUnderHeader ? 0 : headerH) + Math.min(bodyH, bodyMax) + padBottom)

    // lay out the page now: layouts compute their implicit size at the next polish, so without this the island's
    // shape first grows towards a stale height and re-targets a frame later. Widths go top-down and heights come
    // back bottom-up, so polish both ways until the height stops moving
    function settle() {
        const walk = (item, topDown) => {
            if (item.objectName === "pageKept")
                return // a hidden kept page: nothing of it lays out the frame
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
    // the direction of a turn comes from the arrow / wheel / key that asked for it (岛仔 turns by dir, so the wrap from
    // the last page to the first still slides forward, daozai src/app.rs:2816); a dot or another request compares
    // positions (app.rs:2798)
    property int turnDir: 0
    function step(d) {
        if (!multi)
            return
        turnDir = d
        Qt.callLater(() => { root.turnDir = 0 }) // a request the owner refuses leaves no stale direction
        if (multi)
            pageRequested(ring[Island.ringStep(ring.length, index, d)]) // one page over, wraps (daozai src/app.rs:2808)
    }
    property int lastIndex: index
    // page turn, 岛仔's curves (daozai src/app.rs:2860-2913, 6045-6062): the new page slides in from PAGE_SLIDE (32 px)
    // on smoothstep over PAGE_TURN_DURATION (0.34 s) and fades in as 1 - the outgoing page's opacity (smoothstep
    // 0..0.20 s); the title waits, then fades in on smoothstep 0.10..0.23 s. Driven by the frame time, idle at rest
    property real turnTo: 0          // page_to_offset
    property real turnE: A.PAGE_TURN_DURATION // page_e(): seconds since the turn
    readonly property bool turning: turnE < A.PAGE_TURN_DURATION
    onShownIdChanged: {
        activate()
        turnTo = index === lastIndex ? 0 : turnDir !== 0 ? (turnDir > 0 ? A.PAGE_SLIDE : -A.PAGE_SLIDE)
                                              : index > lastIndex ? A.PAGE_SLIDE : -A.PAGE_SLIDE
        turnDir = 0
        lastIndex = index
        body.contentY = 0
        turnE = Theme.reducedMotion ? A.PAGE_TURN_DURATION : 0
    }
    FrameAnimation {
        running: root.turning
        onTriggered: root.turnE = Math.min(A.PAGE_TURN_DURATION, root.turnE + frameTime)
    }
    readonly property real turnBodyOpacity: turning ? 1 - A.pageOutgoingOpacity(1, turnE) : 1
    readonly property real turnHeaderOpacity: turning ? A.pageHeaderAlpha(turnE) : 1

    // the clock beside the pin, as 岛仔's status row: read while open only, once a minute on the minute
    property date now: new Date()
    readonly property var weekdays: ["周日", "周一", "周二", "周三", "周四", "周五", "周六"]
    Timer {
        running: !root.focusCard
        repeat: true
        interval: 60000 - Date.now() % 60000 + 50
        onTriggered: {
            root.now = new Date()
            interval = 60000 - Date.now() % 60000 + 50
        }
    }

    // ---- 岛仔 frame: top bar, ‹ › arrows, dots, wheel (BASELINE §1.4/1.5; daozai src/app.rs:5708-6330) ----
    readonly property var pageItem: activeHost ? activeHost.item : null
    readonly property string pageTitle: pageItem && pageItem.pageTitle !== undefined ? pageItem.pageTitle : ""
    readonly property string pageTitleAccent: pageItem && pageItem.pageTitleAccent !== undefined ? pageItem.pageTitleAccent : ""
    readonly property color pageTitleAccentColor: pageItem && pageItem.pageTitleAccentColor !== undefined ? pageItem.pageTitleAccentColor : Dz.kCYAN
    // a page that draws in the top band where 岛仔 does (music cover at y 13) sets drawsUnderHeader: it then starts at y 0
    readonly property bool drawsUnderHeader: !!(pageItem && pageItem.drawsUnderHeader)
    readonly property var headerActions: pageItem && pageItem.headerActions !== undefined ? pageItem.headerActions : null
    Row { // title: x 15, baseline 25, 14.5 Bold, two colours, gap 1.5 (daozai src/app.rs:6151,6180)
        z: 3
        opacity: root.turnHeaderOpacity
        visible: !root.focusCard && root.pageTitle !== "" && !titleLoader.active
        x: 15; y: 25 - titleA.ascent
        spacing: 1.5
        Text { id: titleA; readonly property real ascent: fm.ascent; text: root.pageTitle; color: "#ffffff"; font.family: Dz.kFONT; font.pointSize: 14.5 * 0.75; /* 14.5 px: main.cpp pins QT_FONT_DPI=96 */ font.weight: Font.Bold
               FontMetrics { id: fm; font: titleA.font } }
        Text { text: root.pageTitleAccent; color: root.pageTitleAccentColor; font: titleA.font }
    }
    // a page that puts its own control at the title spot (置物架 | 剪贴板 pill, daozai src/pages.rs:800) gives headerTitle
    readonly property var headerTitle: pageItem && pageItem.headerTitle !== undefined ? pageItem.headerTitle : null
    Loader {
        id: titleLoader
        z: 3
        opacity: root.turnHeaderOpacity
        x: 15; y: 18 - (item ? item.height / 2 : 0)
        active: !root.focusCard && root.headerTitle !== null && typeof root.headerTitle === "object" && root.headerTitle.createObject !== undefined
        sourceComponent: active ? root.headerTitle : null
    }
    // centre group: [battery][date][clock] centred as one, +6 when the battery is there, clamped to x 155..300
    // (daozai src/app.rs:5705-5750): battery at gx + 8.5, y 18.6, k 0.8; date (11, #D2D2D6) and clock (12.5 Bold)
    // on baseline 22.5. While the island morphs, IslandSurface draws the battery and the clock on their way between
    // the resident bar and here (headerHandOff)
    property var battery: null          // { pct, charging } when 岛仔's show_battery and a battery exist
    property bool headerHandOff: false
    property real headerReveal: 1       // the content's reveal: the date slides 10 px in with it (app.rs:5746)
    readonly property string dateText: (now.getMonth() + 1) + "月" + now.getDate() + "日 " + weekdays[now.getDay()]
    readonly property string clockText: Qt.formatTime(now, "hh:mm")
    TextMetrics { id: dateTm; font.family: Dz.kFONT; font.pointSize: 11 * 0.75; text: root.dateText }
    TextMetrics { id: clockTm; font.family: Dz.kFONT; font.pointSize: 12.5 * 0.75; font.weight: Font.Bold; text: root.clockText }
    readonly property real batterySpace: battery ? 24 : 0
    readonly property real headerGroupW: batterySpace + dateTm.advanceWidth + 8 + clockTm.advanceWidth
    readonly property real headerGroupX: Math.max(155, Math.min(width - 120 - headerGroupW, width / 2 - headerGroupW / 2 + (battery ? 6 : 0)))
    readonly property real headerDateX: headerGroupX + batterySpace
    readonly property real headerClockX: headerDateX + dateTm.advanceWidth + 8
    Item {
        id: dateClock
        z: 3
        anchors.fill: parent
        visible: !root.focusCard
        DzBattery {
            visible: !!root.battery && !root.headerHandOff
            cx: root.headerGroupX + 8.5; cy: 18.6; k: 0.8
            pct: root.battery ? root.battery.pct : -1
            charging: !!root.battery && root.battery.charging
        }
        Text { objectName: "headerDate"; x: root.headerDateX + (1 - root.headerReveal) * 10; y: 22.5 - baselineOffset; text: root.dateText
               color: "#d2d2d6"; font.family: Dz.kFONT; font.pointSize: 11 * 0.75 }
        Text { objectName: "headerClock"; visible: !root.headerHandOff; x: root.headerClockX; y: 22.5 - baselineOffset; text: root.clockText
               color: "#ffffff"; font.family: Dz.kFONT; font.pointSize: 12.5 * 0.75; font.weight: Font.Bold; font.features: { "tnum": 1 } }
    }
    Loader { // page header actions (the 300–380 band), when the page gives them as a Component
        z: 3
        visible: !root.focusCard
        active: root.headerActions !== null && typeof root.headerActions === "object"
        sourceComponent: active && root.headerActions.createObject !== undefined ? root.headerActions : null
        anchors.right: parent.right; anchors.rightMargin: 39
        y: 18 - (item ? item.height / 2 : 0)
    }
    signal settingsRequested(string page) // the gear opens this page's settings tab (daozai src/app.rs:6010-6030)
    Rectangle { // gear: circle centre (394, 18), r 13, hover white α24, glyph scale 0.8 GRAY → WHITE (daozai src/app.rs:6010)
        z: 3
        visible: !root.focusCard
        x: root.width - 26 - 13; y: 18 - 13; width: 26; height: 26; radius: 13
        color: gearHover.hovered ? Qt.rgba(1, 1, 1, 24 / 255) : "transparent"
        Icon { anchors.centerIn: parent; name: "settings"; size: 16; color: gearHover.hovered ? "#ffffff" : Dz.kGRAY }
        HoverHandler { id: gearHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { margin: 1; onTapped: root.settingsRequested(root.shownSlot < 98 ? Island.daozaiPages[root.shownSlot].key : "") }
    }
    // playing music on another page: the playback bars at (367, 18), click → 音乐 (daozai src/app.rs:5799-5805)
    readonly property string playingId: {
        for (const id of pageIds) {
            const c = cardById[id]
            if (c && Island.template(c) === "media" && c.active)
                return id
        }
        return ""
    }
    Row {
        z: 3
        visible: !root.focusCard && root.playingId !== "" && root.shownSlot !== 0 && !(root.headerActions && root.headerActions.createObject !== undefined)
        x: root.width - 53 - width / 2; y: 18 - 6
        spacing: 1.5
        Repeater {
            model: [0.55, 1, 0.7, 0.85]
            Rectangle { required property real modelData; width: 2; radius: 1; height: 12 * modelData; anchors.bottom: parent.bottom; color: Dz.kGREEN }
        }
        TapHandler { onTapped: root.pageRequested(root.playingId) }
    }
    Repeater { // ‹ › at (21, 68) / (PW-21, 68), r 9, ARROW_BG → hover rgb(78,78,82) (daozai src/paint.rs:579, app.rs:6187)
        model: root.multi ? [-1, 1] : []
        Rectangle {
            required property int modelData
            z: 3
            width: 18; height: 18; radius: 9
            x: (modelData < 0 ? 21 : root.width - 21) - 9 + (arrowHover.hovered ? modelData * 0.8 : 0)
            y: 68 - 9
            color: arrowHover.hovered ? Qt.rgba(78/255, 78/255, 82/255, 1) : Dz.kARROW_BG
            scale: arrowTap.pressed ? 0.92 : 1
            Canvas { // chevron: stroke 1.6, size 2.7
                anchors.fill: parent
                onPaint: {
                    const g = getContext("2d"); g.reset()
                    g.strokeStyle = "#ffffff"; g.lineWidth = 1.6; g.lineCap = "round"; g.lineJoin = "round"
                    const k = parent.modelData, s = 2.7, cx = 9 + k * 0.6
                    g.beginPath(); g.moveTo(cx - k * s / 2, 9 - s); g.lineTo(cx + k * s / 2, 9); g.lineTo(cx - k * s / 2, 9 + s); g.stroke()
                }
            }
            HoverHandler { id: arrowHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: arrowTap; onTapped: root.step(parent.modelData) }
        }
    }
    PageDots { // one dot per page of the ring, the shown one 16 wide; hover opens the page dock (qml/PageDots.qml)
        z: 4
        visible: root.multi
        anchors.fill: parent
        pages: root.multi ? root.ring.map(id => Island.pageFace(id, root.cardById[id] || null)) : []
        current: root.index
        hoverSwitch: root.hoverSwitch
        onRequested: id => root.pageRequested(id)
    }
    DzWheelPager { // a list under the pointer scrolls first; its edge turns a page only after a pause (#132)
        enabled: root.multi
        onTurn: d => root.step(d)
    }
    Keys.onLeftPressed: root.step(-1)
    Keys.onRightPressed: root.step(1)

    Item { // the old glyph-tab header: replaced by 岛仔's arrows + dots above, kept hidden for the pin/tray hooks
        id: header
        visible: false
        x: root.padX
        y: root.padTop
        width: root.width - 2 * root.padX
        height: 26
        Flickable { // more glyphs than fit: the strip shows the ones in view only and follows the page shown
            id: strip
            anchors.left: parent.left
            width: Math.max(0, parent.width - status.width - Theme.space2)
            height: parent.height
            clip: true
            contentWidth: glyphRow.width
            contentHeight: height
            interactive: contentWidth > width
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            readonly property int cell: 32 // a glyph's slot: its width and the row's spacing
            readonly property Item at: glyphs.count > root.index ? glyphs.itemAt(root.index) : null
            function follow() {
                const over = contentWidth - width
                contentX = over > 0 ? Math.max(0, Math.min(over, root.index * cell - (width - cell) / 2)) : 0
            }
            Connections { target: root; function onIndexChanged() { strip.follow() } }
            onWidthChanged: follow()
            onContentWidthChanged: follow()
            Behavior on contentX { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durBase; easing.type: Easing.OutCubic } }
            Rectangle { // the page shown: a soft block behind its glyph, springing from glyph to glyph
                objectName: "pageCursor"
                readonly property real target: strip.at ? strip.at.x : 0
                x: target
                y: 1
                width: 30; height: 24; radius: 8
                visible: !!strip.at && strip.at.inView
                color: Qt.rgba(1, 1, 1, 0.14)
                Behavior on x { enabled: !Theme.reducedMotion; SpringAnimation { spring: 3.2; damping: 0.3; epsilon: 0.25 } }
            }
            Row {
                id: glyphRow
                spacing: 2
                Repeater {
                    id: glyphs
                    model: root.pageIds
                    Item {
                        objectName: "pageGlyph"
                        required property string modelData
                        required property int index
                        readonly property bool current: modelData === root.shownId
                        // past the strip's edge its glyph is not drawn at all (a clip alone does not hold under
                        // every renderer while the island scales in)
                        readonly property bool inView: x + width > strip.contentX + 1 && x < strip.contentX + strip.width - 1
                        width: 30; height: 26
                        // the page shown is white, the rest stay readable
                        opacity: current ? 1 : hover.hovered ? 0.85 : 0.55
                        Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                        CardIcon {
                            id: glyphIcon
                            objectName: "glyphIcon"
                            visible: parent.inView
                            anchors.centerIn: parent
                            icon: modelData === "tray" ? Island.face : Island.glyph(root.cardById[modelData] || null)
                            size: 18
                            glyphScale: 0.9
                            radius: 5
                            scale: hover.hovered && !parent.current ? 1.06 : 1
                            Behavior on scale { SpringAnimation { spring: 4; damping: 0.32; epsilon: 0.002 } }
                        }
                        Icon { // the pinned page
                            visible: modelData === root.pinnedId && parent.inView
                            anchors.right: parent.right
                            anchors.top: parent.top
                            name: "pin"; size: 9; color: Theme.brand
                        }
                        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                        // 悬停切换页面 (config general.hover_switch, settings 通用): resting ~200 ms on a glyph opens it
                        Timer {
                            interval: 200
                            running: hover.hovered && !parent.current && root.hoverSwitch
                            onTriggered: root.pageRequested(modelData)
                        }
                        TapHandler { onTapped: root.pageRequested(modelData); onLongPressed: root.pinRequested(modelData) }
                        TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.pinRequested(modelData) }
                    }
                }
            }
        }
        Row {
            id: status
            z: 1
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space2
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.kind === "tray"
                text: "托盘"
                color: Qt.rgba(1, 1, 1, 0.45)
                font.pixelSize: Theme.fontCaption
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.weekdays[root.now.getDay()]
                color: Qt.rgba(1, 1, 1, 0.55)
                font.pixelSize: Theme.fontCaption
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.formatTime(root.now, "hh:mm")
                color: "#ffffff"
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
            GlyphButton {
                anchors.verticalCenter: parent.verticalCenter
                readonly property bool pinned: root.shownId !== "" && root.shownId === root.pinnedId
                iconName: "pin"; size: 14
                color: pinned ? Theme.brand : "#ffffff"
                opacity: pinned ? 1 : 0.45
                tip: pinned ? "取消固定" : "固定此页"
                onClicked: if (root.shownId !== "") root.pinRequested(root.shownId)
            }
        }
    }

    Flickable { // the page: as tall as it is up to bodyMax, then it scrolls; always clipped to the frame
        id: body
        objectName: "pageBody"
        x: root.padX
        y: root.padTop + (root.drawsUnderHeader ? 0 : root.headerH)
        width: root.width - 2 * root.padX
        height: Math.min(root.bodyH, root.bodyMax)
        contentWidth: width
        contentHeight: root.bodyH
        clip: true
        interactive: root.overflowing
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        // the page hosts (pageDelegate below) live in here, made by keep(): one per page visited or made ahead
    }
    // the outgoing page (daozai src/app.rs:6045-6062): it stays where it was and fades out on smoothstep 0..0.20 s while
    // the new page slides and fades in. The copy follows the page while nothing turns and freezes the moment a turn
    // starts, so it still holds the old page's last frame
    ShaderEffectSource {
        id: ghost
        objectName: "pageGhost"
        x: body.x; y: body.y
        width: body.width
        sourceItem: body
        live: !root.turning
        hideSource: false
        visible: root.turning && root.turnTo !== 0 && opacity > 0.001
        opacity: root.turning ? A.pageOutgoingOpacity(1, root.turnE) : 0
    }
    Binding { target: ghost; property: "height"; value: body.height; when: !root.turning; restoreMode: Binding.RestoreNone }
    Rectangle { // where the scrolled page is: a 2 px bar in the right margin, only when the page is taller
        objectName: "pageScroll"
        visible: root.overflowing
        x: root.width - root.padX / 2 - 1
        y: body.y + body.visibleArea.yPosition * body.height
        width: 2
        height: Math.max(16, body.visibleArea.heightRatio * body.height)
        radius: 1
        color: Qt.rgba(1, 1, 1, 0.28)
    }

    DragHandler { // a sideways swipe on a touchpad or touch screen
        target: null
        xAxis.enabled: true
        yAxis.enabled: false
        onActiveChanged: if (!active && Math.abs(translation.x) > 60) root.step(translation.x < 0 ? 1 : -1)
    }

    // ---- kept pages (#54): a page is made once, on its first visit or ahead of it (the ring's neighbours, incubated
    // a few frames at a time once a turn settles), and stays while the island is open. A turn only changes which host
    // is active: the active one slides and fades in, the rest are visible: false, so their timers (running: visible)
    // and animations stop and nothing of them draws. A hidden page keeps the card it had when it was left, so the
    // hub's ticks do not re-lay it out; it takes the live card again when it is shown. Focus pages are not kept
    property string activeKey: ""
    property Item activeHost: null
    property var keptSlots: ({}) // slot -> true for the slot pages that exist (the side cards above read only then)
    // a page's host key: its 岛仔 slot, else its card template; "" shows nothing
    function pageKey(slot, kind, focus) {
        if (focus)
            return kind !== "" ? "focus:" + kind : ""
        if (slot === 98)
            return "tray"
        if ([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12].indexOf(slot) >= 0)
            return "s:" + slot
        return kind !== "" ? "k:" + kind : ""
    }
    // key -> host, made synchronously with createObject (a Repeater made its delegates later when nested in the
    // island's own incubation, so the page shown was missing)
    property var hosts: ({})
    function keep(key, slot, kind, pid) {
        let h = hosts[key]
        if (!h) {
            if (slot >= 0 && slot < 98 && !keptSlots[slot]) {
                const k = Object.assign({}, keptSlots)
                k[slot] = true
                keptSlots = k
            }
            h = pageDelegate.createObject(body.contentItem, { key: key, slot: slot, kind: kind, pid: pid })
            if (!h)
                return null
            h.freeze()
            hosts[key] = h
        }
        return h
    }
    // show the page of shownId: the host it had, else a new one; the host left keeps its card (a focus page goes)
    // worked out from shownId here, not read from shownSlot / kind: onShownIdChanged runs before those bindings have
    // caught up, so they still named the page before (dz:music after the tray got the key "tray" and showed the tray)
    function activate() {
        const sid = shownId
        const slot = focusCard ? 99 : slotFor(sid)
        const c = focusCard ? focusCard : cardById[sid] || (heldCard && heldCard.id === sid ? heldCard : null)
        const kind = sid === "" ? "" : sid === "tray" ? "tray" : Island.template(c) || (heldKindId === sid ? heldKind : "")
        const key = pageKey(slot, kind, !!focusCard)
        if (key === activeKey) {
            if (activeHost)
                activeHost.pid = shownId // the page's card came (dz:music -> the player) or changed
            return
        }
        const old = activeHost
        if (old) {
            old.freeze()
            if (old.key.indexOf("focus:") === 0) {
                delete hosts[old.key]
                old.destroy()
            }
        }
        const h = key === "" ? null : keep(key, slot, kind, sid)
        if (h) {
            h.pid = shownId
            h.shownKind = kind
        }
        activeHost = h
        activeKey = key
    }
    onFocusCardChanged: activate()
    onKindChanged: {
        activate()
        if (activeHost)
            activeHost.shownKind = kind
    }
    // the pages one turn away, made ahead (asynchronously, while hidden) so the next wheel turn only shows them
    function prewarm() {
        if (focusCard || !multi)
            return
        for (const d of [1, -1]) {
            const id = ring[Island.ringStep(ring.length, index, d)]
            const s = slotFor(id)
            const k = id === "tray" ? "tray" : Island.template(cardById[id] || null)
            const key = pageKey(s, k, false)
            if (key !== "" && !hosts[key])
                keep(key, s, k, id)
        }
    }
    onTurningChanged: if (!turning) prewarmTimer.restart()
    Timer { id: prewarmTimer; interval: 120; onTriggered: root.prewarm() } // after the turn / the open morph
    Component.onCompleted: { activate(); prewarmTimer.interval = 450; prewarmTimer.restart() }
    Component {
        id: pageDelegate
        Loader {
            id: host
            required property string key
            required property int slot
            required property string kind
            readonly property bool isActive: key === root.activeKey
            required property string pid    // the ring id it shows (or last showed)
            property string shownKind: kind // the template shown (置物架 | 剪贴板 tab)
            property var held: null
            property var heldOtp: null
            property var heldClip: null
            property var heldShelf: null
            property var heldHx: []
            property var heldAgenda: null
            readonly property var pageCard: isActive ? root.card : held
            readonly property var otpCard: isActive ? root.otpCard : heldOtp
            readonly property var clipCard: isActive ? root.clipCard : heldClip
            readonly property var shelfCard: isActive ? root.shelfCard : heldShelf
            readonly property var hxRows: isActive ? root.hxRows : heldHx
            readonly property var agendaCard: isActive ? root.agendaCard : heldAgenda
            // the card a page draws: 待办 and 健康 always the agenda card, 日程 / 专注 their own, else the agenda card
            readonly property var drawCard: slot === 2 || slot === 4 ? agendaCard
                                          : (slot === 1 || slot === 7) && !(pageCard && pageCard.id) ? agendaCard : pageCard
            function freeze() {
                held = key.indexOf("focus:") === 0 ? root.focusCard : root.cardById[pid] || null
                heldOtp = root.otpCard
                heldClip = root.clipCard
                heldShelf = root.shelfCard
                heldHx = root.hxRows
                heldAgenda = root.agendaCard
            }
            objectName: isActive ? "pageContent" : "pageKept"
            width: body.width
            visible: isActive
            asynchronous: !isActive // made ahead a few frames at a time; shown before it is done: finished at once
            transform: Translate { x: host.isActive && root.turning ? A.pageSlideOffset(root.turnTo, root.turnE) : 0 }
            opacity: isActive ? root.turnBodyOpacity : 1
            // 岛仔 pages by slot (also card-less: the page's own empty state); the pages other lanes add are loaded by file
            readonly property string named: key.indexOf("s:") === 0 && [2, 4, 5, 9, 11, 12].indexOf(slot) >= 0 ? Island.daozaiPages[slot].file : ""
            sourceComponent: named !== "" ? namedPage : slot === 98 ? trayPage
                           : slot === 0 ? media : slot === 1 ? focusRun : slot === 3 ? shelf : slot === 6 ? quota
                           : slot === 7 ? agenda : slot === 8 ? weather : slot === 10 ? stat
                           : kind === "media" ? media
                           : kind === "proxy" ? proxy : kind === "approval" ? approval
                           : kind === "reminder" ? reminder : kind === "voice" ? voice
                           : kind === "notify" ? notify : kind === "otp" ? otp
                           : kind === "clip" ? clip
                           : kind !== "" ? stat : null

            Component { id: media; MediaPage { card: host.pageCard || ({}); hub: root.hub } }
            Component { id: proxy; ProxyPage { card: host.pageCard || ({}); hub: root.hub } }
            Component { id: voice; VoicePage { card: host.pageCard || ({}); hub: root.hub } }
            Component { id: stat; StatPage { card: host.pageCard || ({}); hub: root.hub } }
            Component { id: agenda; AgendaPage { card: host.drawCard || ({}); hub: root.hub } }
            Component { id: focusRun; FocusPage { card: host.drawCard || ({}); hub: root.hub } }
            Component { id: weather; WeatherPage { card: host.pageCard || ({}); hub: root.hub } }
            Component { id: notify; NotifyPage { card: host.pageCard || ({}); hub: root.hub } }
            Component { id: otp; OtpPage { card: host.pageCard || ({}); hub: root.hub } }
            Component {
                id: shelf
                ShelfPage {
                    card: host.shelfCard || ({})
                    clipCard: host.clipCard || ({})
                    tab: host.shownKind === "clip" ? 1 : 0
                    hub: root.hub
                    keepOpen: root.keepOpen
                    onKeepOpenToggled: root.keepOpen = !root.keepOpen
                    onDraggingChanged: root.dragging = dragging
                    Component.onDestruction: root.dragging = false
                }
            }
            Component {
                id: clip
                ClipPage { card: host.pageCard || ({}); hub: root.hub; keepOpen: root.keepOpen; onKeepOpenToggled: root.keepOpen = !root.keepOpen }
            }
            Component { id: quota; QuotaPage { card: host.pageCard || ({}) } }
            Component {
                id: approval
                ApprovalPage {
                    card: host.pageCard || ({})
                    busy: root.focusBusy
                    onAct: id => root.act(host.pageCard, id)
                    onAnswer: text => root.answer(host.pageCard, text)
                }
            }
            Component {
                id: reminder
                ReminderPage { card: host.pageCard || ({}); busy: root.focusBusy; onAct: id => root.act(host.pageCard, id) }
            }
            Component {
                id: trayPage
                TrayPage {
                    tray: root.tray
                    onMenuRequested: (key, x, y) => root.menuRequested(key, x, y)
                    onSettingsRequested: if (root.hub) root.hub.activate("tray", "settings:general")
                }
            }
            Component {
                id: namedPage
                Loader { // a missing file only logs a warning; the frame stays up
                    property var card: host.pageCard
                    source: Qt.resolvedUrl(host.named)
                    onLoaded: {
                        if (!item) return
                        // "in", not !== undefined: a page's own `property var card` starts undefined, so the old test never bound it
                        if ("card" in item) item.card = Qt.binding(() => host.slot === 5 && host.otpCard === host.pageCard ? null : host.drawCard)
                        if ("otpCard" in item) item.otpCard = Qt.binding(() => host.otpCard)
                        if ("hub" in item) item.hub = root.hub
                        if ("cards" in item) item.cards = Qt.binding(() => host.hxRows) // HX 应用: every running HX app
                    }
                    onStatusChanged: if (status === Loader.Error) console.warn("[page] missing", host.named)
                    property string pageTitle: item && item.pageTitle !== undefined ? item.pageTitle : ""
                    property string pageTitleAccent: item && item.pageTitleAccent !== undefined ? item.pageTitleAccent : ""
                    property color pageTitleAccentColor: item && item.pageTitleAccentColor !== undefined ? item.pageTitleAccentColor : Dz.kCYAN
                    property real pageWidth: item && item.pageWidth > 0 ? item.pageWidth : 0 // a wider page (HX 应用 640)
                    property bool drawsUnderHeader: !!(item && item.drawsUnderHeader)
                    property var headerActions: item && item.headerActions !== undefined ? item.headerActions : null
                    property var headerTitle: item && item.headerTitle !== undefined ? item.headerTitle : null
                }
            }
        }
    }
}
