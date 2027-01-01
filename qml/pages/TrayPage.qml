// TrayPage: 系统托盘 in the frame's content area, on the same skeleton as the other pages (岛仔 has no tray page):
// at the left the icon count as the big figure, 个托盘图标 under it and the hovered item's name (its process or app,
// the tooltip's first line) in white; at the right a dark rounded card with every StatusNotifierItem as a glyph in a
// grid, no boxes. Left click Activate (or the menu for menu-only items), middle SecondaryActivate, right click the
// item's menu (drawn by the island, MenuPopup), wheel Scroll. NeedsAttention gets an accent dot, Passive items are
// dimmed; each icon keeps its plain-text tooltip with the name and the app it belongs to (TrayIcon). More icons
// than two rows hold scroll inside the card.
//   TrayPage { tray: trayModel; onMenuRequested: (key, sceneX, sceneY) => ... }
import QtQuick
import HxUi

import "island.js" as Island

Item {
    id: root
    objectName: "trayPage"
    property QtObject tray
    property string hoveredTip: ""
    property string shotHoverKey: "" // screenshots only: the item drawn as if the pointer were on it
    readonly property var titleParts: ["系统", "托盘"]
    readonly property color accent: Island.pageDefs.tray.accent
    readonly property int count: tray ? tray.count : 0
    readonly property int cell: 40
    signal menuRequested(string key, real sceneX, real sceneY)

    implicitWidth: 440
    implicitHeight: 110

    // ---- left: how many, and what is under the pointer --------------------------------------------------------
    Item {
        id: left
        width: Math.round(root.width * 0.27)
        height: parent.height
        Text {
            id: figure
            objectName: "trayCount"
            y: -4
            width: parent.width
            text: String(root.count)
            color: root.count > 0 ? "#ffffff" : Island.style.dim
            font.pixelSize: Theme.fontDisplay + 12
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
        Text {
            y: 48
            width: parent.width
            text: root.tray && !root.tray.hosting ? "托盘服务未运行" : "个托盘图标"
            color: Island.style.dim
            font.pixelSize: Theme.fontLarge - 1
            elide: Text.ElideRight
        }
        Text {
            objectName: "trayHoverLine"
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            width: parent.width
            text: root.hoveredTip !== "" ? root.hoveredTip.split("\n")[0] : root.count > 0 ? "悬停看名字" : ""
            textFormat: Text.PlainText
            color: root.hoveredTip !== "" ? "#ffffff" : "#5a5a5e"
            font.pixelSize: Theme.fontLarge - 1
            font.weight: root.hoveredTip !== "" ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }
    }

    // ---- right: the icons -------------------------------------------------------------------------------------
    Rectangle {
        id: card
        x: left.width + 8
        width: root.width - x
        height: parent.height
        radius: Island.style.cardRadius
        color: Island.style.card
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.06)
        Text {
            visible: root.count === 0
            anchors.centerIn: parent
            width: parent.width - 24
            horizontalAlignment: Text.AlignHCenter
            text: root.tray && !root.tray.hosting ? "没有找到托盘服务 (StatusNotifierWatcher)" : "托盘里没有图标"
            color: Island.style.dim
            font.pixelSize: Theme.fontBody
            elide: Text.ElideRight
        }
        Flickable {
            id: flick
            visible: root.count > 0
            anchors.fill: parent
            anchors.margins: 7
            clip: true
            contentWidth: width
            contentHeight: grid.height
            interactive: contentHeight > height
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            readonly property int columns: Math.max(1, Math.floor(width / root.cell))
            Grid {
                id: grid
                // centred in the card while it fits, from the top once it scrolls
                readonly property int cols: Math.min(flick.columns, Math.max(1, root.count))
                x: Math.round((flick.width - cols * root.cell) / 2)
                y: Math.max(0, Math.round((flick.height - height) / 2))
                columns: cols
                Repeater {
                    model: root.tray
                    TrayIcon {
                        width: root.cell
                        height: 48
                        // a row scrolled out of the card is not drawn and takes no pointer (a clip alone does not
                        // hold under every renderer); opacity, not visible, so the Grid keeps its place
                        readonly property bool inView: y + height > flick.contentY + 1 && y < flick.contentY + flick.height - 1
                        opacity: inView ? 1 : 0
                        enabled: inView
                        forceHover: key === root.shotHoverKey
                        onHoveredChanged: root.hoveredTip = hovered ? tooltip : (root.hoveredTip === tooltip ? "" : root.hoveredTip)
                        onActivated: (x, y) => root.tray.activate(key, x, y)
                        onSecondary: (x, y) => root.tray.secondaryActivate(key, x, y)
                        onContext: (x, y) => root.menuRequested(key, x, y)
                        onScrolled: (d, o) => root.tray.scroll(key, d, o)
                    }
                }
            }
        }
        Rectangle { // more rows than fit: where the card is scrolled, a 2 px bar at its right edge
            objectName: "trayScroll"
            visible: flick.visible && flick.interactive
            x: card.width - 5
            y: flick.y + flick.visibleArea.yPosition * flick.height
            width: 2
            height: Math.max(12, flick.visibleArea.heightRatio * flick.height)
            radius: 1
            color: Qt.rgba(1, 1, 1, 0.28)
        }
    }
}
