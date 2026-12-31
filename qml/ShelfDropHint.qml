// ShelfDropHint: the words of the shelf's drop target, shown while files are dragged over the island
//   ShelfDropHint { anchors.centerIn: parent; detail: true }
import QtQuick
import HxUi

Column {
    property bool detail: true
    spacing: 4
    Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "package"; size: 22; color: Theme.brand }
    Text { anchors.horizontalCenter: parent.horizontalCenter; text: "松手放进置物架"; color: "#ffffff"; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold }
    Text { visible: parent.detail; anchors.horizontalCenter: parent.horizontalCenter; text: "只记住位置, 不复制文件"; color: Qt.rgba(1, 1, 1, 0.55); font.pixelSize: Theme.fontSmall }
}
