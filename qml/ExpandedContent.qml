// ExpandedContent: the open island: header with the card count and a collapse button, then every card with its
// actions and 打开. Scrolls when taller than the island allows.
//   ExpandedContent { hub: Hub; onCollapseRequested: ... }
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as B
import HxUi

Item {
    id: root
    property QtObject hub
    signal collapseRequested()
    implicitHeight: header.implicitHeight + Theme.space3 + list.implicitHeight

    RowLayout {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.space2
        spacing: Theme.space2
        Text {
            text: "灵动岛"
            color: Theme.foreground
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }
        Badge {
            visible: root.hub && root.hub.count > 0
            text: root.hub ? String(root.hub.count) : ""
            tone: "brand"
        }
        Item { Layout.fillWidth: true }
        IconButton {
            iconName: "chevron-up"
            tip: "收起"
            onClicked: root.collapseRequested()
        }
    }

    Flickable {
        id: flick
        anchors.top: header.bottom
        anchors.topMargin: Theme.space3
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentHeight: list.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: contentHeight > height
        interactive: contentHeight > height
        B.ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: list
            width: flick.width
            spacing: Theme.space2
            Repeater {
                model: root.hub
                CardDelegate { hub: root.hub }
            }
            Text {
                visible: root.hub && root.hub.count === 0
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: "现在没有要看的"
                color: Theme.mutedForeground
                font.pixelSize: Theme.fontSmall
            }
        }
    }
}
