// ToggleCard: a value (↑↓ speed, current node) with an on/off switch and the card's other actions. The switch sends
// the action with id "toggle" (or the first action when there is none).
//   ToggleCard { card: model; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

Card {
    id: root
    property var card
    property QtObject hub
    readonly property var acts: root.card.actions || []
    readonly property string toggleId: acts.some(a => a.id === "toggle") ? "toggle" : (acts.length ? acts[0].id : "toggle")
    variant: "outline"
    padding: Theme.space4
    spacing: Theme.space3

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space3
        CardHeader {
            card: root.card
            tint: root.card.active ? Theme.brand : Theme.mutedForeground
            onOpenApp: root.hub.openApp(root.card.id)
        }
        ToggleSwitch {
            checked: root.card.active
            onToggled: root.hub.activate(root.card.id, root.toggleId)
        }
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        text: root.card.value || ""
        color: Theme.foreground
        font.pixelSize: Theme.fontLarge
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
        elide: Text.ElideRight
    }
    ActionRow {
        Layout.fillWidth: true
        actions: root.acts
        skip: [root.toggleId]
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
