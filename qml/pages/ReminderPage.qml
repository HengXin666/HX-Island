// ReminderPage: the urgency-3 reminder when it is due, a transient activity (it pops over the island, gets no page
// dot, and the island goes back to its page once it is answered). Two shapes after 岛仔 (extras.rs draw_notice):
// - a meeting ("会议 15:00") is reminder.png: the calendar tile, the start time big, 「10 分钟后」 in a dark capsule at
//   the top right (小时后 further out, 正在开始 / 已开始 once due), the meeting name bold on one line, a hairline, the time span and place grey at the bottom left and
//   the actions as capsules at the bottom right (加入会议 in the accent);
// - anything else (water, the focus run's end, a todo, rain) is the notice strip: glyph, bold title over a grey line,
//   capsules at the right (TransientBar).
// Every line is one line and elides. Acting on any screen collapses all of them (ReminderController).
//   ReminderPage { card: controller.card; onAct: id => controller.act(id) }
import QtQuick
import QtQuick.Layouts
import HxUi
import "island.js" as Island

Item {
    id: root
    property var card
    property bool busy: false
    readonly property bool isTransient: true // "transient" is a reserved word in QML: the frame reads isTransient
    readonly property var titleParts: ["到点", "提醒"] // = island.js transientTitle, which the frame reads
    readonly property color accent: meeting ? "#0a84ff" : "#3eacf8"
    readonly property var fallbackActions: [
        { id: "snooze", label: "10 分钟后", style: "plain" },
        { id: "silence", label: "静音", style: "plain" },
        { id: "done", label: "知道了", style: "primary" }
    ]
    // 静音 goes first, so it is the one that drops out when the capsules do not all fit (TransientActions)
    readonly property var actions: {
        const a = card && card.actions && card.actions.length ? card.actions : fallbackActions
        return a.filter(x => x.id === "silence").concat(a.filter(x => x.id !== "silence"))
    }
    // "会议 15:00" (agenda_provider.cpp): the start time, else not a meeting
    readonly property var startMatch: /^会议\s*(\d{1,2}):(\d{2})/.exec(card && card.value || "")
    readonly property bool meeting: !!startMatch
    readonly property string startText: meeting ? startMatch[1].padStart(2, "0") + ":" + startMatch[2] : ""
    // the minutes until the start, read while shown, once a minute
    property date now: new Date()
    Timer {
        running: root.meeting && root.visible
        repeat: true
        interval: 60000 - Date.now() % 60000 + 50
        onTriggered: {
            root.now = new Date()
            interval = 60000 - Date.now() % 60000 + 50
        }
    }
    readonly property int minutesLeft: {
        if (!meeting)
            return 0
        const s = new Date(now)
        s.setHours(Number(startMatch[1]), Number(startMatch[2]), 0, 0)
        let d = (s.getTime() - now.getTime()) / 60000
        if (d < -12 * 60)
            d += 24 * 60
        return Math.ceil(d)
    }
    readonly property string countdown: !meeting ? "" : minutesLeft > 90 ? Math.floor(minutesLeft / 60) + " 小时后"
                                      : minutesLeft > 0 ? minutesLeft + " 分钟后" : minutesLeft > -5 ? "正在开始" : "已开始"
    signal act(string actionId)
    // 岛仔's meeting card is 360 x 136, its strip 334 x 44 (app.rs notice_size), at 520/419: the island shows it on its
    // own at that size (ExpandedView.solo, reminder.png); given less (the frame's 110 content area) the rows close up
    implicitWidth: meeting ? 447 : 414
    implicitHeight: meeting ? 169 : 55

    TransientBar {
        visible: !root.meeting
        anchors.fill: parent
        icon: Island.glyph(root.card)
        accent: root.accent
        title: root.card ? root.card.title || "提醒" : ""
        caption: root.card ? root.card.subtitle || root.card.value || "" : "" // the message; the kind line when there is none
        actions: root.actions
        actionsShare: 0.42 // two capsules, as 岛仔's strip (知道了 · 喝一口): 静音 gives way to the words
        enabled_: !root.busy
        onTriggered: id => root.act(id)
    }

    Item { // the meeting card; below 150 high (the frame's 110 content area) the rows close up
        id: meetingCard
        visible: root.meeting
        readonly property bool roomy: root.height >= 150
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.topMargin: roomy ? 22 : 4
        anchors.bottomMargin: roomy ? 16 : 2

        Rectangle { // the calendar tile
            id: tile
            width: meetingCard.roomy ? 45 : 38
            height: width
            radius: width * 0.25
            color: root.accent
            Icon { anchors.centerIn: parent; name: "calendar"; size: Math.round(parent.width * 0.52); color: "#ffffff"; strokeWidth: 2.2 }
        }
        Text { // the start time, as big as 岛仔's 30 px
            id: start
            anchors.left: tile.right
            anchors.leftMargin: 14
            anchors.right: badge.left
            anchors.rightMargin: 10
            y: meetingCard.roomy ? -6 : -4
            text: root.startText
            color: "#ffffff"
            font.pixelSize: meetingCard.roomy ? 37 : 32
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
        Rectangle { // 10 分钟后
            id: badge
            visible: root.countdown !== ""
            anchors.right: parent.right
            y: 2
            width: visible ? countdownText.implicitWidth + 20 : 0
            height: 25
            radius: height / 2
            color: "#1c1c1e"
            Text {
                id: countdownText
                anchors.centerIn: parent
                text: root.countdown
                color: "#ffffff"
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
        }
        Text { // the meeting name: one line
            objectName: "reminderTitle"
            anchors.left: start.left
            anchors.right: parent.right
            anchors.top: start.bottom
            anchors.topMargin: meetingCard.roomy ? -2 : -4
            text: root.card ? root.card.title || "" : ""
            textFormat: Text.PlainText
            color: "#ffffff"
            font.pixelSize: meetingCard.roomy ? Theme.fontTitle : Theme.fontLarge + 1
            font.weight: Font.Bold
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        Rectangle { // the hairline over the bottom row
            visible: meetingCard.height >= 90
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: bottomRow.top
            anchors.bottomMargin: meetingCard.roomy ? 12 : 6
            height: 1
            color: "#242424"
        }
        RowLayout {
            id: bottomRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: 12
            Text { // 15:00 – 16:00 · 3 楼会议室
                Layout.fillWidth: true
                Layout.minimumWidth: 40
                text: root.card ? "今天 · " + (root.card.subtitle || root.startText) : ""
                textFormat: Text.PlainText
                color: "#aeaeb2"
                font.pixelSize: Theme.fontBody
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            TransientActions {
                Layout.preferredWidth: Math.min(implicitWidth, bottomRow.width * 0.52) // 岛仔 has one capsule: 静音 gives way to the time and place
                Layout.preferredHeight: implicitHeight
                actions: root.actions
                accent: root.accent
                pillHeight: meetingCard.roomy ? 30 : 26
                fontSize: Theme.fontBody
                enabled_: !root.busy
                onTriggered: id => root.act(id)
            }
        }
    }
}
