// ProxyPage: a toggle card (HX-Pxy system proxy): node line, ↓ / ↑ speed in large white figures, a pill that is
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
    RowLayout { // ↓ then ↑, as the network page and 岛仔's strip; each half elides its own figure
        Layout.fillWidth: true
        spacing: Theme.space4
        visible: root.connected || !!root.card.value
        Repeater {
            model: root.speed ? [{ g: "arrow-down", v: root.speed.down, c: Theme.info }, { g: "arrow-up", v: root.speed.up, c: Theme.brand }]
                 : root.card.value ? [{ g: "", v: root.card.value, c: Theme.brand }]
                 : [{ g: "arrow-down", v: "–", c: Theme.info }, { g: "arrow-up", v: "–", c: Theme.brand }]
            RowLayout {
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: 0
                spacing: 6
                Icon { visible: modelData.g !== ""; name: modelData.g; size: 16; color: modelData.c; strokeWidth: 2.6 }
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: modelData.v
                    textFormat: Text.PlainText
                    color: modelData.v === "–" ? Qt.rgba(1, 1, 1, 0.4) : "#ffffff"
                    font.pixelSize: Theme.fontStat
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
            }
        }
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
