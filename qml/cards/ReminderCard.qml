// ReminderCard: a reminder in the card list (the drop-down overlay is ReminderSurface). Brand tint, body text,
// actions as soft buttons.
//   ReminderCard { card: model; hub: Hub }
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

    CardHeader {
        card: root.card
        trailing: root.card.value || ""
        onOpenApp: root.hub.openApp(root.card.id)
    }
    ActionRow {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
