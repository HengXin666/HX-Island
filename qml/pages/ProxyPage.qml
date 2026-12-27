// ProxyPage: a toggle card (HX-Pxy system proxy): node line, ↑ / ↓ speed in large white figures, a pill that is
// white while on (tap toggles), other actions as plain labels.
//   ProxyPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    readonly property var toggle: (card.actions || []).find(a => a.id === "toggle" || a.id === "system-proxy") || null
    readonly property var speed: Island.speeds(card.value)
    // hx-pxyd streams traffic only while the island is open, so the first sample lands about a second after the
    // page is laid out: the speed row is there from the start ("–" until then) instead of growing the island late.
    // The provider lists actions only while hx-pxyd answers
    readonly property bool connected: (card.actions || []).length > 0
    spacing: Theme.space4

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        title: root.card.title || ""
        subtitle: root.card.subtitle || ""
        GlyphButton {
            visible: !!root.toggle
            text: root.card.active ? "已开启" : "已关闭"
            size: Theme.fontSmall
            filled: !!root.card.active
            color: root.card.active ? "#ffffff" : Qt.rgba(1, 1, 1, 0.55)
            onClicked: root.hub.activate(root.card.id, root.toggle.id)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space6
        visible: root.connected || !!root.card.value
        Repeater {
            model: root.speed ? [{ g: "arrow-up", v: root.speed.up }, { g: "arrow-down", v: root.speed.down }]
                 : root.card.value ? [{ g: "", v: root.card.value }]
                 : [{ g: "arrow-up", v: "–" }, { g: "arrow-down", v: "–" }]
            RowLayout {
                required property var modelData
                spacing: 6
                Icon { visible: modelData.g !== ""; name: modelData.g; size: 16; color: Theme.brand; strokeWidth: 2.6 }
                Text {
                    text: modelData.v
                    color: "#ffffff"
                    font.pixelSize: Theme.fontStat
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
            }
        }
        Item { Layout.fillWidth: true }
    }
    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        skip: root.toggle ? [root.toggle.id] : []
        openLabel: root.card.openApp ? "打开" : ""
        onTriggered: id => root.hub.activate(root.card.id, id)
        onOpenRequested: root.hub.openApp(root.card.id)
    }
}
