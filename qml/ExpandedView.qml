// ExpandedView: the inside of the expanded island: a row of app glyphs to jump between activities (and the tray
// drawer), ONE activity laid out at a time; the row is also the page indicator (the shown page's glyph is white and
// underlined, the underline springs to the next one). Wheel or swipe sideways switches and the page slides in from
// that side. In focus mode (an interrupt or an approval) only the focused card shows, with no row. The pin at the end of the row
// (or a right click / long press on a glyph) asks to keep that page: the island then always opens on it.
//   ExpandedView { hub: Hub; tray: trayModel; pageIds: pager.order; cardById: {...}; pageId: "mpris/x"; pinnedId: "";
//                  onPageRequested: id => ...; onPinRequested: id => ... }
// pageIds: the page ids, locked while open (PageFocus), "tray" for the drawer; cardById: id -> card. The glyph row is
// built from the ids alone, so a card update changes a glyph or the page's values in place and rebuilds nothing
import QtQuick
import QtQuick.Layouts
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
    implicitHeight: column.implicitHeight + (multi ? 12 : 20) + 18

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
        slide.from = index === lastIndex ? 0 : index > lastIndex ? 18 : -18
        lastIndex = index
        if (!Theme.reducedMotion)
            swap.restart()
    }
    ParallelAnimation {
        id: swap
        OpacityAnimator { target: content; from: 0; to: 1; duration: Theme.durBase; easing.type: Easing.OutQuad }
        NumberAnimation { id: slide; target: shift; property: "x"; to: 0; duration: Theme.durSlow * 0.8; easing.type: Easing.OutCubic }
    }

    ColumnLayout {
        id: column
        x: 22
        y: root.multi ? 12 : 20
        width: root.width - 44
        spacing: 12

        RowLayout {
            id: glyphRow
            visible: root.multi
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                id: glyphs
                model: root.pageIds
                Item {
                    objectName: "pageGlyph"
                    required property string modelData
                    required property int index
                    readonly property bool current: modelData === root.shownId
                    implicitWidth: 32; implicitHeight: 30
                    // the page shown is white, the rest stay readable
                    opacity: current ? 1 : hover.hovered ? 0.85 : 0.6
                    Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                    CardIcon {
                        id: glyphIcon
                        objectName: "glyphIcon"
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: -2
                        icon: modelData === "tray" ? Island.face : Island.glyph(root.cardById[modelData] || null)
                        size: 20
                        glyphScale: 0.9
                        radius: 5
                        scale: parent.current ? 1.08 : hover.hovered ? 1.04 : 1
                        Behavior on scale { SpringAnimation { spring: 4; damping: 0.32; epsilon: 0.002 } }
                    }
                    Icon { // the pinned page
                        visible: modelData === root.pinnedId
                        anchors.right: parent.right
                        anchors.top: parent.top
                        name: "pin"; size: 9; color: Theme.brand
                    }
                    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.pageRequested(modelData); onLongPressed: root.pinRequested(modelData) }
                    TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.pinRequested(modelData) }
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: root.kind === "tray" ? "托盘" : ""
                color: Qt.rgba(1, 1, 1, 0.45)
                font.pixelSize: Theme.fontSmall
            }
            GlyphButton {
                readonly property bool pinned: root.shownId !== "" && root.shownId === root.pinnedId
                iconName: "pin"; size: 15
                color: pinned ? Theme.brand : "#ffffff"
                opacity: pinned ? 1 : 0.45
                tip: pinned ? "取消固定" : "固定此页"
                onClicked: if (root.shownId !== "") root.pinRequested(root.shownId)
            }
        }
        Item { // the underline under the page's glyph: springs from glyph to glyph instead of jumping
            visible: root.multi
            Layout.fillWidth: true
            Layout.topMargin: -14
            implicitHeight: 2
            readonly property Item at: glyphs.count > root.index ? glyphs.itemAt(root.index) : null
            Rectangle {
                objectName: "pageUnderline"
                readonly property real target: parent.at ? parent.at.x + (parent.at.width - width) / 2 : 0
                x: target
                width: 14; height: 2; radius: 1
                color: "#ffffff"
                Behavior on x { enabled: !Theme.reducedMotion; SpringAnimation { spring: 3.2; damping: 0.3; epsilon: 0.25 } }
            }
        }
        Loader {
            id: content
            objectName: "pageContent"
            Layout.fillWidth: true
            Layout.topMargin: root.multi ? -4 : 0
            transform: Translate { id: shift }
            sourceComponent: root.kind === "tray" ? trayPage : root.kind === "media" ? media
                           : root.kind === "proxy" ? proxy : root.kind === "approval" ? approval
                           : root.kind === "reminder" ? reminder : root.kind === "voice" ? voice
                           : root.kind === "agenda" ? agenda
                           : root.kind === "weather" ? weather
                           : root.kind === "notify" ? notify : root.kind === "otp" ? otp
                           : root.kind === "shelf" ? shelf : root.kind === "clip" ? clip
                           : root.kind === "quota" ? quota
                           : root.kind !== "" ? stat : null
        }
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
    Component { id: weather; WeatherPage { card: root.card || ({}) } }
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
        TrayPage { tray: root.tray; onMenuRequested: (key, x, y) => root.menuRequested(key, x, y) }
    }
}
