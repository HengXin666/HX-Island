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

Item {
    id: root
    objectName: "expandedView"
    property QtObject hub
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
    // config.json general.hover_switch, live through the hub (the fixture hub has none: off)
    readonly property bool hoverSwitch: !!hub && hub.hoverSwitch === true
    readonly property int index: Math.max(0, pageIds.indexOf(pageId))
    readonly property string shownId: focusCard ? "focus" : index < pageIds.length ? pageIds[index] : ""
    // a page whose card left while open keeps its last card (a stand-in) and its page item: the Loader below must not
    // drop to null and back between the card leaving and PageFocus moving to another page
    readonly property var liveCard: cardById[shownId] || null
    property var heldCard: null
    onLiveCardChanged: if (liveCard) heldCard = liveCard
    readonly property var card: focusCard ? focusCard : liveCard || (heldCard && heldCard.id === shownId ? heldCard : null)
    readonly property string liveKind: shownId === "" ? "" : shownId === "tray" ? "tray" : Island.template(card)
    property string heldKind: ""
    onLiveKindChanged: if (liveKind !== "") heldKind = liveKind
    readonly property string kind: shownId === "" ? "" : liveKind || heldKind
    readonly property bool multi: !focusCard && pageIds.length > 1
    signal pageRequested(string id)
    signal pinRequested(string id) // toggles: the pinned page unpins
    signal act(var card, string actionId)
    signal answer(var card, string text)
    signal menuRequested(string key, real sceneX, real sceneY)

    implicitWidth: 420
    // the frame (docs: HX-Home docs/island-design-vs-daozai.md): 420 wide, as tall as the page, between minH and
    // maxH; a taller page scrolls inside the body, which clips, so nothing a page draws ever leaves the island
    readonly property int padX: Theme.space5
    readonly property int padTop: multi ? 10 : 18
    readonly property int padBottom: 16
    readonly property int headerH: multi ? 26 + 10 : 0
    readonly property int minH: 120
    readonly property int maxH: 380
    readonly property real bodyH: content.item ? Math.ceil(content.item.implicitHeight) : 0
    readonly property real bodyMax: maxH - padTop - headerH - padBottom
    readonly property bool overflowing: bodyH > bodyMax + 0.5
    implicitHeight: Math.max(minH, padTop + headerH + Math.min(bodyH, bodyMax) + padBottom)

    // lay out the page now: layouts compute their implicit size at the next polish, so without this the island's
    // shape first grows towards a stale height and re-targets a frame later. Widths go top-down and heights come
    // back bottom-up, so polish both ways until the height stops moving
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
        if (multi)
            pageRequested(pageIds[(index + d + pageIds.length) % pageIds.length])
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

    // the clock beside the pin, as 岛仔's status row: read while open only, once a minute on the minute
    property date now: new Date()
    readonly property var weekdays: ["周日", "周一", "周二", "周三", "周四", "周五", "周六"]
    Timer {
        running: root.multi
        repeat: true
        interval: 60000 - Date.now() % 60000 + 50
        onTriggered: {
            root.now = new Date()
            interval = 60000 - Date.now() % 60000 + 50
        }
    }

    Item { // the header: the page glyphs (the tabs and the page indicator), the tray label, the clock, the pin
        id: header
        visible: root.multi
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
        y: root.padTop + root.headerH
        width: root.width - 2 * root.padX
        height: Math.min(root.bodyH, root.bodyMax)
        contentWidth: width
        contentHeight: root.bodyH
        clip: true
        interactive: root.overflowing
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        Loader {
            id: content
            objectName: "pageContent"
            width: body.width
            transform: Translate { id: shift }
            sourceComponent: root.kind === "tray" ? trayPage : root.kind === "media" ? media
                           : root.kind === "proxy" ? proxy : root.kind === "approval" ? approval
                           : root.kind === "reminder" ? reminder : root.kind === "voice" ? voice
                           : root.kind === "agenda" ? agenda
                           : root.kind === "progress" && root.card && root.card.provider === "agenda" ? focusRun
                           : root.kind === "weather" ? (root.card && root.card.detail && root.card.detail.unset ? weatherUnset : weather)
                           : root.kind === "notify" ? notify : root.kind === "otp" ? otp
                           : root.kind === "shelf" ? shelf : root.kind === "clip" ? clip
                           : root.kind === "quota" ? quota
                           : root.kind !== "" ? stat : null
        }
    }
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

    WheelHandler { // over the tray icons their own handler takes the wheel (Scroll)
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

    Component { id: media; MediaPage { card: root.card || ({}); hub: root.hub } }
    Component { id: proxy; ProxyPage { card: root.card || ({}); hub: root.hub } }
    Component { id: voice; VoicePage { card: root.card || ({}); hub: root.hub } }
    Component { id: stat; StatPage { card: root.card || ({}); hub: root.hub } }
    Component { id: agenda; AgendaPage { card: root.card || ({}); hub: root.hub } }
    Component { id: focusRun; FocusPage { card: root.card || ({}); hub: root.hub } }
    Component { id: weather; WeatherPage { card: root.card || ({}) } }
    Component { id: weatherUnset; WeatherUnsetPage { card: root.card || ({}); hub: root.hub } }
    Component { id: notify; NotifyPage { card: root.card || ({}); hub: root.hub } }
    Component { id: otp; OtpPage { card: root.card || ({}); hub: root.hub } }
    Component {
        id: shelf
        ShelfPage {
            card: root.card || ({})
            hub: root.hub
            keepOpen: root.keepOpen
            onKeepOpenToggled: root.keepOpen = !root.keepOpen
            onDraggingChanged: root.dragging = dragging
            Component.onDestruction: root.dragging = false
        }
    }
    Component {
        id: clip
        ClipPage { card: root.card || ({}); hub: root.hub; keepOpen: root.keepOpen; onKeepOpenToggled: root.keepOpen = !root.keepOpen }
    }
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
        TrayPage {
            tray: root.tray
            onMenuRequested: (key, x, y) => root.menuRequested(key, x, y)
            onSettingsRequested: if (root.hub) root.hub.activate("tray", "settings:general")
        }
    }
}
