// KeepOpenButton: 保持展开, a small pill: while on (brand tint), the island stays open when the pointer leaves it
// (dragging a file out of the shelf, copying from the clip list into another window); it resets each time the island
// opens.
//   KeepOpenButton { on: view.keepOpen; onClicked: view.keepOpen = !view.keepOpen }
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

B.AbstractButton {
    id: root
    property bool on: false
    objectName: "keepOpen"
    implicitWidth: row.implicitWidth + 2 * Theme.space2 + 2
    implicitHeight: 24
    hoverEnabled: true
    Accessible.name: "保持展开"
    B.ToolTip.visible: hovered
    B.ToolTip.delay: 600
    B.ToolTip.text: on ? "移开时收起" : "移开时也不收起"

    background: Rectangle {
        radius: height / 2
        color: root.on ? Theme.brandSoft : root.hovered ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.08)
        border.width: root.on ? 1 : 0
        border.color: Qt.rgba(Theme.brand.r, Theme.brand.g, Theme.brand.b, 0.5)
        Behavior on color { ColorAnimation { duration: Theme.durFast } }
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        scale: root.pressed ? 0.94 : 1
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Theme.space1
            Icon { anchors.verticalCenter: parent.verticalCenter; name: "pin"; size: 12; color: root.on ? Theme.brand : Qt.rgba(1, 1, 1, 0.6) }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "保持展开"
                color: root.on ? Theme.brand : Qt.rgba(1, 1, 1, 0.7)
                font.pixelSize: Theme.fontSmall
            }
        }
    }
}
