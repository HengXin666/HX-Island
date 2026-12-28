// ExpandedView: the inside of the expanded island: a row of small app glyphs to jump between activities (and the
// tray drawer), ONE activity laid out at a time, dots under it; wheel or swipe sideways switches. In focus mode
// (an interrupt or an approval) only the focused card shows, with no row and no dots. The pin at the end of the row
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
    onShownIdChanged: if (!Theme.reducedMotion) { swap.restart() }
    ParallelAnimation {
        id: swap
        OpacityAnimator { target: content; from: 0.2; to: 1; duration: Theme.durBase }
        ScaleAnimator { target: content; from: 0.97; to: 1; duration: Theme.durBase; easing.type: Easing.OutCubic }
    }

    ColumnLayout {
        id: column
        x: 22
        y: root.multi ? 12 : 20
        width: root.width - 44
        spacing: 12

        RowLayout {
            visible: root.multi
            Layout.fillWidth: true
            spacing: 2
            Repeater {
                model: root.pageIds
                Item {
                    objectName: "pageGlyph"
                    required property string modelData
                    readonly property bool current: modelData === root.shownId
                    implicitWidth: 28; implicitHeight: 24
                    opacity: current ? 1 : hover.hovered ? 0.7 : 0.38
                    CardIcon {
                        objectName: "glyphIcon"
                        anchors.centerIn: parent
                        icon: modelData === "tray" ? Island.face : Island.glyph(root.cardById[modelData] || null)
                        size: picture ? 16 : 17
                        radius: 4
                    }
                    Rectangle {
                        visible: parent.current
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        width: 12; height: 2; radius: 1
                        color: "#ffffff"
                    }
                    Icon { // the pinned page
                        visible: modelData === root.pinnedId
                        anchors.right: parent.right
                        anchors.top: parent.top
                        name: "pin"; size: 9; color: Theme.brand
                    }
                    HoverHandler { id: hover }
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
        Loader {
            id: content
            objectName: "pageContent"
            Layout.fillWidth: true
            Layout.topMargin: root.multi ? 2 : 0
            sourceComponent: root.kind === "tray" ? trayPage : root.kind === "media" ? media
                           : root.kind === "proxy" ? proxy : root.kind === "approval" ? approval
                           : root.kind === "reminder" ? reminder : root.kind === "voice" ? voice
                           : root.kind !== "" ? stat : null
        }
        Row {
            visible: root.multi
            Layout.alignment: Qt.AlignHCenter
            spacing: 6
            Repeater {
                model: root.pageIds.length
                Rectangle {
                    objectName: "pageDot"
                    required property int index
                    width: 6; height: 6; radius: 3
                    color: Qt.rgba(1, 1, 1, index === root.index ? 0.9 : 0.25)
                    TapHandler { margin: 4; onTapped: root.pageRequested(root.pageIds[index]) }
                }
            }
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
