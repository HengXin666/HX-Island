// ReminderPage: the urgency-3 reminder (water) in the island itself, every screen at once: what kind, a large
// white title, the message, then 10 分钟后 / 静音 as labels and 喝了 as the white pill. Acting on any screen
// collapses all of them (ReminderController).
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
        spacing: 8
        CardIcon { icon: Island.glyph(root.card); size: 16; tint: Theme.brand }
        Text {
            text: root.card.value || "提醒"
            color: Qt.rgba(1, 1, 1, 0.5)
            font.pixelSize: Theme.fontSmall
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 2
        text: root.card.title || ""
        color: "#ffffff"
        font.pixelSize: Theme.fontTitle + 2
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.subtitle || ""
        color: Qt.rgba(1, 1, 1, 0.72)
        font.pixelSize: Theme.fontBody
        wrapMode: Text.Wrap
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
