// StatPage: a progress or stat card (HX-Hako backup, HX-webx services, system stats): header with the big value,
// a thin white bar with the percentage when the card has progress, the actions as labels.
//   StatPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    readonly property bool hasProgress: card.progress >= 0
    spacing: Theme.space3

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        tint: root.card.urgency >= 2 ? Theme.warning : "#ffffff"
        title: root.card.title || ""
        subtitle: root.card.subtitle || ""
        trailing: root.card.kind === "progress" && root.hasProgress ? Math.round(root.card.progress * 100) + "%"
                                                                      : root.card.value || ""
    }
    LiveProgress {
        Layout.fillWidth: true
        visible: root.hasProgress
        implicitHeight: 5
        progress: root.hasProgress ? root.card.progress : 0
        color: root.card.kind === "progress" ? Theme.brand : "#ffffff"
    }
    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        openLabel: root.card.openApp ? "打开" : ""
        onTriggered: id => root.hub.activate(root.card.id, id)
        onOpenRequested: root.hub.openApp(root.card.id)
    }
}
