// ApprovalPage: something waits for a yes or no (ArchGuard polkit, home-write guard). Shield, 需要授权, the action
// and the program asking, then 拒绝 as a label and 允许 as the white pill. High risk (urgency 3) turns the shield
// and the heading red; the island behind it tints red too (IslandSurface). Nothing here approves by itself.
//   ApprovalPage { card: activity; onAct: id => hub.activate(card.id, id) }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property bool busy: false
    readonly property bool high: Island.highRisk(card)
    readonly property color tint: high ? "#ff5a5a" : Theme.warning
    signal act(string actionId)
    spacing: Theme.space3

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Icon { name: root.high ? "triangle-alert" : "shield"; size: 20; color: root.tint; strokeWidth: 2.2 }
        Text {
            text: root.high ? "需要授权 · 高风险" : "需要授权"
            color: root.high ? "#ff8a8a" : "#ffffff"
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }
        Item { Layout.fillWidth: true }
        Text {
            text: root.card.subtitle || ""
            color: Qt.rgba(1, 1, 1, 0.45)
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideLeft
            Layout.maximumWidth: 170
        }
    }
    Text {
        Layout.fillWidth: true
        text: root.card.title || ""
        color: "#ffffff"
        font.pixelSize: Theme.fontLarge
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.value || ""
        color: Qt.rgba(1, 1, 1, 0.6)
        font.family: Theme.fontMono
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WrapAnywhere
        maximumLineCount: 3
        elide: Text.ElideRight
        lineHeight: 1.15
    }
    ActionBar {
        Layout.fillWidth: true
        Layout.topMargin: 2
        actions: root.card.actions || []
        enabled_: !root.busy
        onTriggered: id => root.act(id)
    }
}
