// UnreadBadge: 岛仔's unread marks. Default a plain red dot (r 2.6, rgb 255,72,72) for the top right of an app icon;
// with `tag` set (account number or "?") also the light account chip (r 6, gray 238, 8.5 px bold gray 28) that 岛仔
// draws at the icon's bottom right. `count` keeps the old API: 0 hides it.
//   UnreadBadge { count: group.unread; tag: "2" }
import QtQuick
import HxUi

Item {
    id: root
    property int count: 0
    property bool ring: false            // kept for callers; 岛仔's dot has no ring
    property int pixelSize: 8            // unused, API compatibility
    property string tag: ""
    readonly property real dotR: 2.6                       // daozai src/app.rs draw_unread_capsule circle(x+10,cy-9,2.6)
    readonly property color dotColor: Qt.rgba(1, 72 / 255, 72 / 255, 1) // daozai src/app.rs Color32::from_rgb(255,72,72)
    readonly property real tagR: 6.0                       // daozai src/app.rs circle(x+10,cy+8.5,6.0)
    readonly property real tagFont: 8.5                    // daozai src/app.rs centered_text(...,8.5,W::Bold)
    visible: count > 0
    implicitWidth: 2 * dotR
    implicitHeight: 2 * dotR

    Rectangle {
        width: 2 * root.dotR; height: width; radius: root.dotR
        color: root.dotColor
    }
    Rectangle { // account chip, 17.5 px below the dot (cy-9 -> cy+8.5)
        visible: root.tag !== ""
        x: root.dotR - root.tagR; y: root.dotR + 17.5 - root.tagR
        width: 2 * root.tagR; height: width; radius: root.tagR
        color: Qt.rgba(238 / 255, 238 / 255, 238 / 255, 1)
        Text {
            anchors.centerIn: parent
            text: root.tag
            color: Qt.rgba(28 / 255, 28 / 255, 28 / 255, 1)
            font.pixelSize: root.tagFont
            font.bold: true
        }
    }
}
