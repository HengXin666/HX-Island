// BatteryRing: the battery's charge as a thin ring with the number inside (岛仔's top bar and resident pill): white
// on a dim track, red at 20 % and below.
//   BatteryRing { percent: Hub.battery; size: 18 }
import QtQuick

Item {
    id: root
    property int percent: 0
    property int size: 18
    implicitWidth: size
    implicitHeight: size
    ProgressRing {
        anchors.fill: parent
        size: root.size
        thickness: Math.max(1.5, root.size / 9)
        value: Math.max(0, Math.min(1, root.percent / 100))
        color: root.percent <= 20 ? "#ff5a5a" : "#ffffff"
        trackColor: Qt.rgba(1, 1, 1, 0.22)
    }
    Text {
        anchors.centerIn: parent
        text: root.percent
        color: "#ffffff"
        font.pixelSize: Math.max(7, Math.round(root.size * 0.42))
        font.weight: Font.Bold
        font.features: { "tnum": 1 }
    }
}
