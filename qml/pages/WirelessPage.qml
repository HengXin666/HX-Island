// WirelessPage: 岛仔's 无线设备 page (daozai src/bluetooth_ui.rs:455 page_wireless). Up to three battery rings
// centred, the percentage under each in the battery colour, the name in grey; a link-blue ring with 「已连接」 for a
// device that reports no battery; 岛仔's own empty state when nothing is connected.
//   WirelessPage { card: activity }   (card.detail.devices: [{name, battery (0-100 or null), charging}])
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    objectName: "wirelessPage"
    property var card
    readonly property var devices: ((card && card.detail && card.detail.devices) || []).slice(0, 3)

    readonly property real pageWidth: 419            // page contract
    readonly property real pageHeight: 194           // daozai src/app.rs:3370 (BLUETOOTH_PAGE)
    readonly property string pageTitle: "无线"
    readonly property string pageTitleAccent: "设备"
    readonly property color pageTitleAccentColor: dzCYAN
    readonly property var headerActions: []

    readonly property color dzWHITE: "#ffffff"
    readonly property color dzGRAY: "#b2b2ba"   // daozai src/theme.rs:27 GRAY
    readonly property color dzDIM: "#8e8e99"    // daozai src/theme.rs:28 DIM
    readonly property color dzCYAN: "#66dbff" // daozai src/theme.rs:20 CYAN
    readonly property color dzGREEN: "#30d158"   // daozai src/theme.rs:22
    readonly property color dzYELLOW: "#ffc43d" // daozai src/theme.rs:35
    readonly property color dzORANGE: "#ff8a3d" // daozai src/theme.rs:37
    readonly property color dzRED: "#f23046"    // daozai src/theme.rs:13
    readonly property color dzLINK: "#0a84ff"   // daozai src/theme.rs:17
    readonly property real dzRING_R: 29                 // daozai src/bluetooth_ui.rs:477 (r, non-compact)
    readonly property real dzRING_W: 4    // daozai src/bluetooth_ui.rs:477 (w)
    readonly property real dzCOL_W: 82   // daozai src/bluetooth_ui.rs:477
    readonly property real dzGAP: 12     // daozai src/bluetooth_ui.rs:477
    readonly property real dzRING_Y: 80  // daozai src/bluetooth_ui.rs:477
    readonly property real dzPCT_Y: 127  // daozai src/bluetooth_ui.rs:477 (baseline)
    readonly property real dzNAME_Y: 146 // daozai src/bluetooth_ui.rs:477 (baseline)

    width: pageWidth
    height: pageHeight

    function tone(p) { return p >= 50 ? dzGREEN : p >= 25 ? dzYELLOW : p >= 10 ? dzORANGE : dzRED }

    // empty: daozai src/bluetooth_ui.rs:467-470
    Item {
        visible: root.devices.length === 0
        anchors.fill: parent
        Text { x: 209.5 - width / 2; y: 112 - 13; text: "还没有连接的设备"; color: root.dzWHITE; font.pixelSize: 13; font.weight: Font.DemiBold }
        Text { x: 209.5 - width / 2; y: 135 - 10.5; text: "连接蓝牙设备或插入支持的 2.4G 接收器"; color: root.dzDIM; font.pixelSize: 11 }
    }

    Repeater {
        model: root.devices
        delegate: Item {
            readonly property bool hasBattery: modelData.battery !== undefined && modelData.battery !== null
            readonly property color ink: hasBattery ? root.tone(modelData.battery) : root.dzLINK
            readonly property real cx: 209.5 + (index - (root.devices.length - 1) / 2) * (root.dzCOL_W + root.dzGAP)
            x: cx - root.dzCOL_W / 2; y: 0; width: root.dzCOL_W; height: root.pageHeight
            Shape {
                anchors.fill: parent
                ShapePath { strokeColor: Qt.rgba(1, 1, 1, 0.08); strokeWidth: root.dzRING_W; fillColor: "transparent"
                    PathAngleArc { centerX: root.dzCOL_W / 2; centerY: root.dzRING_Y; radiusX: root.dzRING_R; radiusY: root.dzRING_R; startAngle: 0; sweepAngle: 360 } }
                ShapePath { strokeColor: ink; strokeWidth: hasBattery ? root.dzRING_W : 1.5; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                    PathAngleArc { centerX: root.dzCOL_W / 2; centerY: root.dzRING_Y; radiusX: root.dzRING_R; radiusY: root.dzRING_R; startAngle: -90
                        sweepAngle: hasBattery ? 3.6 * modelData.battery : 360 } }
            }
            Text { anchors.horizontalCenter: parent.horizontalCenter; y: root.dzPCT_Y - 15; text: hasBattery ? modelData.battery + "%" : (modelData.charging ? "充电中" : "已连接")
                color: ink; font.pixelSize: 15; font.weight: Font.Bold }
            Text { anchors.horizontalCenter: parent.horizontalCenter; y: root.dzNAME_Y - 10; width: root.dzCOL_W - 2; horizontalAlignment: Text.AlignHCenter
                text: modelData.name || ""; color: root.dzGRAY; font.pixelSize: 10; elide: Text.ElideRight }
        }
    }
}
