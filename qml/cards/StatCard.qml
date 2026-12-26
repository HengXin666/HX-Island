// StatCard: one figure with a caption (services online, last backup) as a StatTile beside the header.
//   StatCard { card: model; hub: Hub }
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

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space3
        CardHeader {
            card: root.card
            tint: root.card.urgency >= 2 ? Theme.warning : Theme.brand
            onOpenApp: root.hub.openApp(root.card.id)
        }
        StatTile {
            visible: !!root.card.value
            value: root.card.value || ""
            valueSize: Theme.fontTitle
            Layout.minimumWidth: implicitWidth // the figure stays whole, the subtitle elides instead
            tint: root.card.urgency >= 2 ? Theme.warning : Theme.foreground
        }
    }
    ProgressBar {
        visible: root.card.progress >= 0
        Layout.fillWidth: true
        value: Math.max(0, root.card.progress)
        tone: root.card.urgency >= 2 ? "warning" : "brand"
    }
    ActionRow {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
