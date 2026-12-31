// KeepOpenButton: 保持展开, 岛仔's round pin at the header's right edge (daozai src/app.rs draw_hold_open): a 21 px
// circle, clear until hovered, green while on; the island stays open when the pointer leaves it. It resets each time
// the island opens.
//   KeepOpenButton { on: view.keepOpen; onClicked: view.keepOpen = !view.keepOpen }
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

B.AbstractButton {
    id: root
    property bool on: false
    readonly property int hitW: 25                    // daozai src/app.rs:5987 hit(354,5,25,26)
    readonly property int hitH: 26                    // daozai src/app.rs:5987
    readonly property real circleR: 10.5              // daozai src/app.rs:6002 circle(367,18,10.5)
    readonly property color activeBg: "#234d41"       // daozai src/app.rs:6000 rgb(35,77,65)
    readonly property color activeFg: "#b5f4dc"       // daozai src/app.rs:6001 rgb(181,244,220)
    readonly property color gray: "#b2b2ba"           // daozai src/theme.rs:27 GRAY
    objectName: "keepOpen"
    implicitWidth: hitW
    implicitHeight: hitH
    hoverEnabled: true
    Accessible.name: "保持展开"
    B.ToolTip.visible: hovered
    B.ToolTip.delay: 600
    B.ToolTip.text: on ? "取消保持展开" : "保持展开"

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: 2 * root.circleR
            height: width
            radius: root.circleR
            color: root.on ? root.activeBg : Qt.rgba(1, 1, 1, root.hovered ? 30 / 255 : 0)
            Behavior on color { ColorAnimation { duration: 120 } }
        }
    }
    contentItem: Item {
        scale: root.pressed ? 0.9 : 1
        Icon {
            anchors.centerIn: parent
            name: "pin"
            size: 13
            color: root.on ? root.activeFg : root.hovered ? "#ffffff" : root.gray
        }
    }
}
