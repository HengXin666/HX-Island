// CompactContent: the island on hover: the first three cards (most urgent first, as the hub sorts them).
//   CompactContent { hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    property QtObject hub
    property int limit: 3
    spacing: Theme.space2

    Repeater {
        model: root.hub
        CardDelegate {
            hub: root.hub
            active: index < root.limit
            visible: active
        }
    }
    Text {
        visible: root.hub && root.hub.count === 0
        Layout.fillWidth: true
        Layout.topMargin: Theme.space2
        Layout.bottomMargin: Theme.space2
        horizontalAlignment: Text.AlignHCenter
        text: "现在没有要看的"
        color: Theme.mutedForeground
        font.pixelSize: Theme.fontSmall
    }
    Text {
        visible: root.hub && root.hub.count > root.limit
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: "还有 " + (root.hub ? root.hub.count - root.limit : 0) + " 张, 点一下展开"
        color: Theme.textFaint
        font.pixelSize: Theme.fontCaption
    }
}
