// ReminderPage: 岛仔's reminder card 1:1 (ref/reminder.png, daozai health/meeting reminder): the source tile on the
// left (purple mail / calendar / water), the start time big, "10 分钟后" chip on the right, the title in bold under
// the time, a hairline, then "今天 · 11月3日" muted on the left and the action as a grey 查看 pill on the right
// (the card's primary action; the others are kept as small labels left of it). Acting collapses every screen.
//   ReminderPage { card: controller.card; onAct: id => controller.act(id) }
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    objectName: "reminderPage"
    property var card
    property bool busy: false
    readonly property var fallbackActions: [
        { id: "snooze", label: "10 分钟后", style: "plain" },
        { id: "silence", label: "静音", style: "plain" },
        { id: "done", label: "喝了", style: "primary" }
    ]
    signal act(string actionId)

    // ref/reminder.png geometry (2x px of 岛仔's card): content x 195..605, y 20..156
    readonly property real ox: 195
    readonly property real oy: 22
    readonly property real u: width / 410
    function dx(v) { return (v - ox) * u }
    function dy(v) { return (v - oy) * u }
    readonly property color pURPLE: Qt.rgba(124/255, 92/255, 230/255, 1)  // ref mail tile
    readonly property color bTN: Qt.rgba(40/255, 40/255, 43/255, 1)       // daozai src/theme.rs:29 BTN
    readonly property color mUTED: Qt.rgba(142/255, 142/255, 150/255, 1)  // daozai src/calendar_ui.rs:396

    readonly property var actions: card && card.actions && card.actions.length ? card.actions : fallbackActions
    readonly property var primary: actions.find(a => a.style === "primary") || actions[0]
    readonly property var others: actions.filter(a => a !== primary)
    // "会议 15:00" -> time "15:00"; else the first hh:mm in the subtitle
    readonly property string timeText: {
        const m = ((card && card.value) || "").match(/\d{1,2}:\d{2}/) || ((card && card.subtitle) || "").match(/\d{1,2}:\d{2}/)
        return m ? m[0] : ((card && card.value) || "提醒")
    }
    readonly property date now: new Date()

    implicitWidth: 410
    implicitHeight: dy(156)

    Rectangle { // source tile 44 x 44, r 9
        x: root.dx(195); y: root.dy(35); width: root.u * 44; height: width; radius: root.u * 9
        color: root.pURPLE
        Icon { anchors.centerIn: parent; name: Island.glyph(root.card); size: root.u * 26; color: "#ffffff" }
    }
    Text { // 12:17
        x: root.dx(255); y: root.dy(41) - height / 2
        text: root.timeText
        color: "#ffffff"; font.pixelSize: root.u * 36; font.weight: Font.DemiBold; font.features: { "tnum": 1 }
    }
    Rectangle { // 10 分钟后 chip
        readonly property string label: ((root.card && root.card.value) || "").replace(root.timeText, "").trim()
        visible: label !== ""
        x: root.dx(605) - width; y: root.dy(29)
        width: Math.min(chipT.implicitWidth + root.u * 20, root.u * 200); height: root.u * 24; radius: height / 2
        color: root.bTN
        Text { id: chipT; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - root.u * 20)
            text: parent.label; color: "#ffffff"; font.pixelSize: root.u * 13; font.weight: Font.DemiBold; elide: Text.ElideRight }
    }
    Text { // title
        objectName: "reminderTitle"
        x: root.dx(255); y: root.dy(81) - height / 2
        width: root.dx(605) - x
        text: (root.card && root.card.title) || ""
        color: "#ffffff"; font.pixelSize: root.u * 17; font.weight: Font.Bold; elide: Text.ElideRight
    }
    Rectangle { x: root.dx(195); y: root.dy(104); width: root.dx(605) - x; height: 1; color: Qt.rgba(1, 1, 1, 0.1) }
    Text { // 今天 · 11月3日, or the subtitle
        x: root.dx(195); y: root.dy(138) - height / 2
        width: root.dx(400) - x
        text: (root.card && root.card.subtitle) || ("今天 · " + (root.now.getMonth() + 1) + "月" + root.now.getDate() + "日")
        color: root.mUTED; font.pixelSize: root.u * 13; elide: Text.ElideRight
    }
    Row { // the other actions as small labels, then the primary pill
        x: root.dx(605) - width; y: root.dy(123)
        spacing: root.u * 12
        Repeater {
            model: root.others
            Text {
                required property var modelData
                height: root.u * 30; verticalAlignment: Text.AlignVCenter
                text: modelData.label; color: root.mUTED; font.pixelSize: root.u * 13
                TapHandler { enabled: !root.busy; onTapped: root.act(parent.modelData.id) }
            }
        }
        Rectangle {
            width: Math.max(root.u * 90, pT.implicitWidth + root.u * 28); height: root.u * 30; radius: height / 2
            color: root.bTN
            Text { id: pT; anchors.centerIn: parent; text: root.primary ? root.primary.label : "查看"
                color: "#ffffff"; font.pixelSize: root.u * 13; font.weight: Font.Bold }
            TapHandler { enabled: !root.busy; onTapped: if (root.primary) root.act(root.primary.id) }
        }
    }
}
