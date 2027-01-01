// TimeIslandPage: 岛仔's 时光岛 page (daozai src/time_island.rs:120 page_time_island): a timeline across the day
// at y 182 from x 42, 335 wide, with the weather and the agenda over it, and the hint under it. HX-Island has no
// timeline data yet, so this shows the line, the current hour and 岛仔's hint (no invented layout).
//   TimeIslandPage { card: activity }
import QtQuick

Item {
    id: root
    objectName: "timeIslandPage"
    property var card

    readonly property real pageWidth: 419
    readonly property real pageHeight: dzHEIGHT
    readonly property string pageTitle: "时光"
    readonly property string pageTitleAccent: "岛"
    readonly property color pageTitleAccentColor: "#66dbff" // daozai src/theme.rs:20 CYAN
    readonly property var headerActions: []

    readonly property real dzHEIGHT: 268   // daozai src/time_island.rs:17
    readonly property real dzLEFT: 42      // daozai src/time_island.rs:18
    readonly property real dzSPAN: 335     // daozai src/time_island.rs:19
    readonly property real dzY: 182        // daozai src/time_island.rs:20

    width: pageWidth
    height: pageHeight

    readonly property real frac: { const d = new Date(); return (d.getHours() * 60 + d.getMinutes()) / 1440 }

    Rectangle { x: root.dzLEFT; y: root.dzY - 1; width: root.dzSPAN; height: 2; radius: 1; color: Qt.rgba(1, 1, 1, 0.16) }
    Repeater {
        model: 5
        delegate: Text { x: root.dzLEFT + root.dzSPAN * index / 4 - width / 2; y: root.dzY + 10
            text: String(index * 6).padStart(2, "0") + ":00"; color: Qt.rgba(1, 1, 1, 0.40); font.pixelSize: 9 }
    }
    Rectangle { x: root.dzLEFT + root.dzSPAN * root.frac - 5; y: root.dzY - 5; width: 10; height: 10; radius: 5; color: "#ffffff" }
    Text { x: 209.5 - width / 2; y: 90; text: Qt.formatTime(new Date(), "hh:mm"); color: "#ffffff"; font.pixelSize: 30; font.weight: Font.Bold }
    Text { x: 209.5 - width / 2; y: 128; text: "本机时间"; color: Qt.rgba(1, 1, 1, 0.62); font.pixelSize: 11 }
    Text { x: 209.5 - width / 2; y: root.dzHEIGHT - 26; text: "拖动时间轴，预览接下来的时光"; color: Qt.rgba(1, 1, 1, 0.40); font.pixelSize: 10 }
}
