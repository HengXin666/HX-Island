// ApprovalCard: something waits for a yes or no (polkit, home-write guard). Warning tint, the danger action first in
// red, buttons share the row; nothing here approves by itself.
//   ApprovalCard { card: model; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

Card {
    id: root
    property var card
    property QtObject hub
    variant: "outline"
    padding: Theme.space4
    spacing: Theme.space3
    border.color: Qt.rgba(Theme.warning.r, Theme.warning.g, Theme.warning.b, 0.45)

    CardHeader {
        card: root.card
        tint: Theme.warning
        onOpenApp: root.hub.openApp(root.card.id)
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        text: root.card.value || ""
        color: Theme.foreground
        font.family: Theme.fontMono
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WrapAnywhere
        maximumLineCount: 3
        elide: Text.ElideRight
    }
    ActionRow {
        Layout.fillWidth: true
        fill: true
        size: "md"
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
