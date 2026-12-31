// NotifyPill: the live part of the compact pill for unread notifications. Up to three other apps with unread
// (the newest one is the pill's leading icon already) as small icons that overlap, each on a black ring, then the
// red total ("99+"). 岛仔 stacks one icon per source with a red dot; the pill here has room for the count.
//   NotifyPill { card: activity }
import QtQuick
import HxUi

Row {
    id: root
    property var card
    readonly property var others: (card && card.items ? card.items : []).slice(1, 4)
    spacing: Theme.space1 + 2

    Row {
        anchors.verticalCenter: parent.verticalCenter
        visible: root.others.length > 0
        spacing: -3
        Repeater {
            model: root.others
            Rectangle {
                required property var modelData
                width: 20
                height: 20
                radius: 6
                color: "#000000"
                CardIcon {
                    anchors.centerIn: parent
                    icon: (modelData.icon || "") + "|brand:" + HxBrands.brandFor(modelData.name || "") + "|bell"
                    size: 16
                    radius: 4
                }
            }
        }
    }
    UnreadBadge {
        anchors.verticalCenter: parent.verticalCenter
        count: parseInt(root.card && root.card.value ? root.card.value : "0") || 0
        pixelSize: Theme.fontCaption
    }
}
