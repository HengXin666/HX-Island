// ReminderPage: the urgency-3 reminder (water, a meeting, the focus run's end) in the island itself, every screen at
// once: what kind, a large white title on up to two lines, the message on up to three, then 10 分钟后 / 静音 as
// labels and 喝了 as the white pill. Acting on any screen collapses all of them (ReminderController).
//   ReminderPage { card: controller.card; onAct: id => controller.act(id) }
import QtQuick
import QtQuick.Layouts
import HxUi
import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property bool busy: false
    readonly property var fallbackActions: [
        { id: "snooze", label: "10 分钟后", style: "plain" },
        { id: "silence", label: "静音", style: "plain" },
        { id: "done", label: "喝了", style: "primary" }
    ]
    signal act(string actionId)
    spacing: Theme.space2

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        CardIcon { icon: Island.glyph(root.card); size: 16; tint: Theme.brand }
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 40
            text: root.card.value || "提醒"
            color: Qt.rgba(1, 1, 1, 0.5)
            font.pixelSize: Theme.fontSmall
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
    Text { // a long meeting name takes two lines, then ends in …
        objectName: "reminderTitle"
        Layout.fillWidth: true
        Layout.topMargin: 2
        text: root.card.title || ""
        color: "#ffffff"
        font.pixelSize: Theme.fontTitle + 2
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        lineHeight: 1.1
    }
    Text { // the time and the place, or the message: three lines at most
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.subtitle || ""
        color: Qt.rgba(1, 1, 1, 0.72)
        font.pixelSize: Theme.fontBody
        font.features: { "tnum": 1 }
        wrapMode: Text.Wrap
        maximumLineCount: 3
        elide: Text.ElideRight
        lineHeight: 1.2
    }
    ActionBar {
        Layout.fillWidth: true
        Layout.topMargin: Theme.space2
        actions: root.card.actions && root.card.actions.length ? root.card.actions : root.fallbackActions
        enabled_: !root.busy
        onTriggered: id => root.act(id)
    }
}
