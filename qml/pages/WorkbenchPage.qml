// WorkbenchPage: 岛仔's 工作台 on one page: 日程, 待办, 消息, 置物架 and 剪贴板, switched by a small text switch at the
// top left of the content area so the section shown is always named. Each section is laid out as 岛仔 lays out its
// page: 待办 and 消息 in two columns (headline and capsule buttons left, the #1c1c1e list card right); 日程 as 岛仔's
// calendar (the month left, the day right); 置物架 as five file tiles and 剪贴板 as one list card across the whole
// width, their buttons small on the switch's line.
// The page fills the content area the frame gives it (about 440 x 110) and never grows; the frame draws the page
// name from titleParts (one per section: 今日日程, 待办清单, 通知消息, 置物架, 剪贴板) and the arrows and dots.
// It reads the cards themselves (agenda, notify, otp, shelf, clip: workbench.js feed), so the providers are untouched
// and every action still goes to hub.activate / hub.answer on the card it belongs to.
//   WorkbenchPage { cards: island.cards; hub: Hub; keepOpen: view.keepOpen; onKeepOpenToggled: ...; onDraggingChanged: ... }
import QtQuick
import HxUi

import "workbench.js" as Wb

Item {
    id: root
    objectName: "workbenchPage"
    property var cards: []
    property QtObject hub
    property bool keepOpen: false   // 保持展开 (shelf, clip): the island stays open when the pointer leaves
    property bool dragging: false   // a shelf file is being dragged out
    property string section: ""     // "" until opened: then workbench.js opening()
    signal keepOpenToggled()

    readonly property var feed: Wb.feed(cards)
    readonly property var info: Wb.section(section)
    readonly property var titleParts: info.title
    readonly property color accent: info.accent
    // spec §4: the two columns and the type sizes
    readonly property int leftW: Math.round(width * 0.45)
    readonly property int gap: 12
    readonly property int switchH: 22
    readonly property int pillH: 26
    readonly property color muted: "#8e8e93"
    // the times the rows print and the agenda's "12 分钟后" move only while the page is on screen
    property real clock: Date.now()
    property var clockNow: null     // shots: the frame's fixed clock (11月1日 周日 09:41), so the calendar agrees
    readonly property date today: clockNow ? clockNow : new Date(clock)

    function act(card, id) {
        if (hub && card && id)
            hub.activate(card.id, id)
    }
    function show(id) {
        section = id
        Wb.picked = id
    }

    Component.onCompleted: if (section === "") section = Wb.opening(feed, clock)
    Timer {
        interval: 30000
        repeat: true
        running: root.visible
        onTriggered: root.clock = Date.now()
    }

    Row { // the switch: every section by name, the one shown on a lighter capsule
        id: switcher
        objectName: "wbSwitch"
        z: 1
        width: root.leftW
        height: root.switchH
        readonly property real textSum: Wb.sections.reduce((n, s) => n + segFont.advanceWidth(s.label), 0)
        readonly property real pad: Math.max(3, Math.floor((width - textSum - 2) / (2 * Wb.sections.length)))
        FontMetrics { id: segFont; font.pixelSize: 12; font.weight: Font.Bold }
        Repeater {
            model: Wb.sections
            Item {
                id: seg
                objectName: "wbSeg"
                required property var modelData
                required property int index
                readonly property bool current: modelData.id === root.section
                readonly property bool dot: modelData.id === "inbox" && (Wb.unread(root.feed) > 0 || root.feed.otp.length > 0)
                width: Math.ceil(segFont.advanceWidth(modelData.label)) + 2 * switcher.pad
                height: switcher.height
                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: seg.current ? "#2c2c2e" : hover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                }
                Text {
                    id: label
                    anchors.centerIn: parent
                    text: seg.modelData.label
                    color: seg.current ? "#ffffff" : hover.hovered ? "#d1d1d6" : root.muted
                    font.pixelSize: 12
                    font.weight: seg.current ? Font.Bold : Font.Normal
                }
                Rectangle { // unread messages or a code waiting
                    visible: seg.dot
                    x: label.x + label.width + 1
                    y: label.y
                    width: 5; height: 5; radius: 2.5
                    color: Theme.destructive
                }
                HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.show(seg.modelData.id) }
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData.label
            }
        }
    }

    Loader {
        id: body
        objectName: "wbBody"
        anchors.fill: parent
        sourceComponent: root.section === "todo" ? todo : root.section === "inbox" ? inbox
                       : root.section === "shelf" ? shelf : root.section === "clip" ? clip : agenda
    }

    Component { id: agenda; WbAgenda { wb: root; card: root.feed.agenda } }
    Component { id: todo; WbTodo { wb: root; card: root.feed.agenda } }
    Component { id: inbox; WbInbox { wb: root; inbox: root.feed.inbox; otp: root.feed.otp } }
    Component {
        id: shelf
        WbShelf {
            wb: root
            card: root.feed.shelf
            onDraggingChanged: root.dragging = dragging
            Component.onDestruction: root.dragging = false
        }
    }
    Component { id: clip; WbClip { wb: root; card: root.feed.clip } }
}
