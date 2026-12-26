// ProgressCard: a running job (backup, download). progress -1 = indeterminate.
//   ProgressCard { card: model; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

Card {
    id: root
    property var card
    property QtObject hub
    readonly property bool known: root.card.progress >= 0
    variant: "outline"
    padding: Theme.space4
    spacing: Theme.space3

    CardHeader {
        card: root.card
        trailing: root.card.value || (root.known ? Math.round(root.card.progress * 100) + "%" : "")
        onOpenApp: root.hub.openApp(root.card.id)
    }
    ProgressBar {
        Layout.fillWidth: true
        value: root.known ? root.card.progress : 0
        indeterminate: !root.known && root.card.active
    }
    ActionRow {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
