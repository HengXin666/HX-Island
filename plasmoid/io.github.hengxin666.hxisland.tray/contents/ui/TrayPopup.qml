// The popup: every item as a tile (left click Activate, middle SecondaryActivate, right click its menu), and an
// item's menu as a page pushed over the grid. A page leaves with Back, the popup closing, or a menu entry chosen
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.kirigami as Kirigami
import "sni.js" as Sni

Item {
    id: popup
    required property var tray
    readonly property int columns: 4
    readonly property int tileWidth: Kirigami.Units.gridUnit * 5
    readonly property int tileHeight: Kirigami.Units.gridUnit * 4 + Kirigami.Units.smallSpacing
    // one height while open, from the grid; menu pages scroll inside it
    readonly property int headerHeight: Kirigami.Units.gridUnit * 2 + Kirigami.Units.smallSpacing * 2
    readonly property int gridHeight: headerHeight + Math.max(1, Math.ceil(tray.ordered.length / columns)) * tileHeight + Kirigami.Units.largeSpacing

    Layout.preferredWidth: columns * tileWidth + Kirigami.Units.largeSpacing * 2
    Layout.minimumWidth: Layout.preferredWidth
    Layout.maximumWidth: Layout.preferredWidth
    Layout.preferredHeight: Math.min(Kirigami.Units.gridUnit * 26, Math.max(Kirigami.Units.gridUnit * 13, gridHeight))
    Layout.minimumHeight: Layout.preferredHeight
    Layout.maximumHeight: Layout.preferredHeight

    // the dbusmenu the open pages belong to: { service, path }; "closed" goes out once when they are gone
    property var menu: null

    function entryAt(address) {
        return tray.entries.find(e => e.address === address) ?? null;
    }
    function openMenu(entry, path) {
        const a = Sni.split(entry.address);
        Sni.layout(a.service, path, node => {
            if (!node || !popup.tray.expanded)
                return;
            closeMenu();
            popup.menu = { service: a.service, path: path };
            Sni.event(a.service, path, 0, "opened");
            stack.push(menuPage, { entry: entry, node: node, topLevel: true });
        });
    }
    function openSubmenu(page, node) {
        Sni.aboutToShow(menu.service, menu.path, node.id, fresh => {
            if (!fresh) {
                stack.push(menuPage, { entry: page.entry, node: node, topLevel: false });
                return;
            }
            Sni.layout(menu.service, menu.path, root => {
                const find = n => n.id === node.id ? n : n.children.reduce((hit, c) => hit || find(c), null);
                stack.push(menuPage, { entry: page.entry, node: (root && find(root)) || node, topLevel: false });
            });
        });
    }
    function trigger(page, node) {
        Sni.event(menu.service, menu.path, node.id, "clicked");
        tray.used(page.entry);
        tray.expanded = false;
    }
    function closeMenu() {
        if (menu)
            Sni.event(menu.service, menu.path, 0, "closed");
        menu = null;
    }
    function back() {
        if (stack.depth <= 1)
            return;
        if (stack.depth === 2)
            closeMenu();
        stack.pop();
    }

    Connections {
        target: popup.tray
        function onMenuRequestChanged() {
            const r = popup.tray.menuRequest;
            if (!r)
                return;
            popup.tray.menuRequest = null;
            const entry = popup.entryAt(r.address);
            if (entry)
                popup.openMenu(entry, r.path);
        }
        function onExpandedChanged() {
            if (popup.tray.expanded)
                return;
            popup.closeMenu();
            stack.pop(null, QQC2.StackView.Immediate);
        }
    }
    Component.onCompleted: tray.menuRequestChanged()

    QQC2.StackView {
        id: stack
        anchors.fill: parent
        clip: true
        initialItem: gridPage
        pushEnter: Transition {
            ParallelAnimation {
                NumberAnimation { property: "x"; from: stack.width * 0.25; to: 0; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }
        }
        pushExit: Transition {
            NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Kirigami.Units.shortDuration }
        }
        popEnter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
        popExit: Transition {
            ParallelAnimation {
                NumberAnimation { property: "x"; from: 0; to: stack.width * 0.25; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
                NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }
        }
    }

    Component {
        id: gridPage
        GridPage {
            tray: popup.tray
            columns: popup.columns
            tileWidth: popup.tileWidth
            tileHeight: popup.tileHeight
            onMenuRequested: (entry, item, x, y) => popup.tray.openMenu(entry, item, x, y)
        }
    }
    Component {
        id: menuPage
        MenuPage {
            tray: popup.tray
            onBack: popup.back()
            onSubmenu: node => popup.openSubmenu(this, node)
            onTriggered: node => popup.trigger(this, node)
        }
    }
}
