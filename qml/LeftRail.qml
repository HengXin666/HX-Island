// LeftRail: the rail on the open island's left, the mirror of the message rail (SideRail, mirrored), with what
// 设置 › 外观 › 左侧栏 (left_rail.mode) puts in it:
//   switcher  运行中的程序 (default): one icon per open window (WindowTasks, src/core/window_tasks.h, KWin's window list
//             read-only), the foreground one on a light tile with a bar on the outer edge, minimised ones dimmed; a
//             click brings that window to the front; the wheel scrolls when they do not fit
//   widgets   the data tiles the user picked, in their order (left_rail.widgets: cpu 处理器与内存, net 网速, battery 电量,
//             weather 天气, agenda 下一个日程, quota 额度), each a small label over its value, read from the island's
//             own cards (the same providers as the resident bar and the pages)
//   off       nothing (IslandSurface does not show the rail)
//   LeftRail { mode: "switcher"; windows: windows.windows; tiles: [...]; pageH: 180; appear: 1; onActivateWindow: id => ... }
pragma ComponentBehavior: Bound
import QtQuick

SideRail {
    id: rail
    property string mode: "switcher"
    property var windows: []   // WindowTasks.windows
    property var tiles: []     // [{ key, label, value, sub }] (IslandSurface leftTiles)
    signal activateWindow(string id)
    mirrored: true
    model: mode === "widgets" ? tiles : windows
    fullW: mode === "widgets" ? 60 : 40
    slotH: mode === "widgets" ? 46 : 36
    maxSlots: mode === "widgets" ? 3 : Math.max(3, Math.floor((pageH - gap - 4) / 36))
    hoverW: mode === "widgets" ? 52 : 32
    clickable: mode !== "widgets"
    onActivate: entry => { if (rail.mode !== "widgets" && entry) rail.activateWindow(entry.id) }

    delegate: rail.mode === "widgets" ? tileDelegate : windowDelegate

    Component {
        id: windowDelegate
        Item {
            id: w
            readonly property var entry: parent ? parent.entry : null
            readonly property bool active: !!entry && !!entry.active
            readonly property string icon: entry ? String(entry.icon || "") : ""
            width: parent ? parent.width : 0
            height: parent ? parent.height : 0
            opacity: entry && entry.minimized ? 0.55 : 1
            Rectangle { // the foreground window: a light tile and a bar on the outer edge
                objectName: "activeWindowTile"
                visible: w.active
                anchors.centerIn: parent
                width: 32; height: 32; radius: 9
                color: Qt.rgba(1, 1, 1, 0.16)
            }
            Rectangle {
                visible: w.active
                x: rail.mirrored ? 1.5 : w.width - 4.5; y: (w.height - 14) / 2
                width: 3; height: 14; radius: 1.5
                color: Qt.rgba(1, 1, 1, 0.9)
            }
            Image {
                id: img
                anchors.centerIn: parent
                width: 22; height: 22
                sourceSize: Qt.size(44, 44)
                smooth: true; mipmap: true
                asynchronous: true
                source: w.icon === "" ? "" : w.icon.startsWith("/") ? "file://" + w.icon : "image://appicon/" + w.icon
            }
            Rectangle { // no icon: the app's first letter in a disc
                visible: img.status !== Image.Ready
                anchors.centerIn: parent
                width: 22; height: 22; radius: 11
                color: Qt.hsla((w.entry ? w.hash(String(w.entry.appId || w.entry.title)) : 0) / 360, 0.45, 0.42, 1)
                Text {
                    anchors.centerIn: parent
                    text: w.entry ? String(w.entry.appId || w.entry.title || "?").replace(/^.*\./, "").charAt(0).toUpperCase() : ""
                    color: "white"
                    font.family: Dz.kFONT; font.pixelSize: 12; font.weight: Font.Bold
                }
            }
            function hash(s) { let h = 0; for (let i = 0; i < s.length; ++i) h = (h * 31 + s.charCodeAt(i)) % 360; return h }
        }
    }
    Component {
        id: tileDelegate
        Item {
            id: t
            readonly property var entry: parent ? parent.entry : null
            width: parent ? parent.width : 0
            height: parent ? parent.height : 0
            Column {
                anchors.centerIn: parent
                spacing: 1
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: t.entry ? t.entry.label : ""
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.family: Dz.kFONT; font.pixelSize: 9
                }
                Text {
                    objectName: "railTileValue"
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, t.width - 6)
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: t.entry ? t.entry.value : ""
                    color: "white"
                    font.family: Dz.kFONT; font.pixelSize: 12.5; font.weight: Font.Bold
                }
                Text {
                    visible: text !== ""
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, t.width - 6)
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: t.entry && t.entry.sub ? t.entry.sub : ""
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.family: Dz.kFONT; font.pixelSize: 8.5
                }
            }
        }
    }
}
