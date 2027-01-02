// TrayPage: the island's tray drawer: every StatusNotifierItem as a glyph in a grid, no boxes. Left click
// Activate (or the menu for menu-only items), middle SecondaryActivate, right click the item's menu (drawn by the
// island, MenuPopup), wheel Scroll. NeedsAttention gets an accent dot, Passive items are dimmed. The line under the
// grid names the hovered item; 设置… at its right end opens the island's settings window.
//   TrayPage { tray: trayModel; onMenuRequested: (key, sceneX, sceneY) => ...; onSettingsRequested: ... }
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    objectName: "trayPage"
    property QtObject tray
    property string hoveredTip: ""
    property string shotHoverKey: "" // screenshots only: the item drawn as if the pointer were on it
    readonly property int cell: 56
    readonly property int columns: Math.max(1, Math.floor(width / cell))
    signal menuRequested(string key, real sceneX, real sceneY)
    signal settingsRequested()
    spacing: Theme.space2

    Text {
        visible: !root.tray || root.tray.count === 0
        Layout.fillWidth: true
        Layout.topMargin: Theme.space4
        Layout.bottomMargin: Theme.space4
        horizontalAlignment: Text.AlignHCenter
        text: root.tray && !root.tray.hosting ? "没有找到托盘服务 (StatusNotifierWatcher)" : "托盘里没有图标"
        color: Qt.rgba(1, 1, 1, 0.5)
        font.pixelSize: Theme.fontSmall
    }
    Grid {
        id: grid
        visible: !!root.tray && root.tray.count > 0
        Layout.alignment: Qt.AlignHCenter
        columns: Math.min(root.columns, root.tray ? root.tray.count : 1)
        Repeater {
            model: root.tray
            TrayIcon {
                width: root.cell
                height: 58 // icon, then its name (10.5 px)
                forceHover: key === root.shotHoverKey
                onHoveredChanged: root.hoveredTip = hovered ? tooltip : (root.hoveredTip === tooltip ? "" : root.hoveredTip)
                onActivated: (x, y) => root.tray.activate(key, x, y)
                onSecondary: (x, y) => root.tray.secondaryActivate(key, x, y)
                onContext: (x, y) => root.menuRequested(key, x, y)
                onScrolled: (d, o) => root.tray.scroll(key, d, o)
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space2
        Text {
            objectName: "trayHoverLine"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            horizontalAlignment: Text.AlignHCenter
            text: !grid.visible ? "" : root.hoveredTip !== "" ? root.hoveredTip.split("\n")[0] : root.tray ? root.tray.count + " 个托盘图标" : ""
            color: Qt.rgba(1, 1, 1, root.hoveredTip !== "" ? 0.75 : 0.4)
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Rectangle { // 设置…: the island's own entry in its tray menu
            objectName: "traySettings"
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: settingsRow.implicitWidth + 2 * Theme.space2
            implicitHeight: 24
            radius: 12
            color: settingsTap.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.06)
            Row {
                id: settingsRow
                anchors.centerIn: parent
                spacing: 4
                Icon { name: "settings"; size: 13; color: Theme.mediaInkMuted; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "设置…"; color: Theme.mediaInkMuted; font.pixelSize: Theme.fontSmall; anchors.verticalCenter: parent.verticalCenter }
            }
            MouseArea {
                id: settingsTap
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.settingsRequested()
            }
        }
    }
}
