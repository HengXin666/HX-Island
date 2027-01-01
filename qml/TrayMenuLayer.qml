// TrayMenuLayer: a tray item's menu, drawn by the island over its surface (MenuPopup), asked for over D-Bus: the
// item's menu is fetched (tray.contextMenu) and opens where the right click was; a click anywhere else on the
// surface closes it. Lives on the IslandSurface root, full size.
//   TrayMenuLayer { anchors.fill: parent; tray: trayModel; onClosed: ... }  openFor(key, point in this item)
import QtQuick
import HxUi

Item {
    id: root
    property QtObject tray: null
    readonly property alias popup: menu
    signal closed()
    property point anchor: Qt.point(0, 0)
    property string pending: ""
    function openFor(key, at) {
        if (!tray)
            return
        anchor = at
        pending = key
        const g = root.mapToGlobal(at.x, at.y)
        tray.contextMenu(key, Math.round(g.x), Math.round(g.y))
    }
    Connections {
        target: root.tray
        function onMenuChanged() {
            if (root.tray.menu.length && root.tray.menuKey === root.pending) {
                menu.model = root.tray.menu
                if (!menu.opened)
                    menu.openAt(root.anchor.x, root.anchor.y)
            } else if (!root.tray.menu.length && menu.opened) {
                menu.close()
            }
        }
    }
    MouseArea { // a click anywhere else on the surface closes the menu
        anchors.fill: parent
        enabled: menu.opened
        visible: enabled
        acceptedButtons: Qt.AllButtons
        onPressed: menu.close()
    }
    MenuPopup {
        id: menu
        z: 1
        fill: "#1c1c1e" // one step above the island's black, like iOS menus over the Dynamic Island
        onTriggered: entry => root.tray.menuEvent(entry.id)
        onSubmenuOpened: entry => root.tray.menuAboutToShow(entry.id)
        onClosed: {
            root.pending = ""
            if (root.tray)
                root.tray.closeMenu()
            root.closed()
        }
    }
}
