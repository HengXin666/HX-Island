// HX Tray: the StatusNotifierItems of Plasma's own tray host. The most used ones (rank.js, usage.js) sit on the
// panel, the expand button opens every item, and right click opens the item's menu inside the same popup
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.private.systemtray as SystemTray
import "rank.js" as Rank
import "usage.js" as Usage
import "sni.js" as Sni

PlasmoidItem {
    id: root

    // live TrayEntry objects, in the order the tray registered them
    property var entries: []
    // bumped when the set, a status, the usage or the config changes; held while the pointer is on the row or the
    // popup is open, so an icon never moves under the pointer
    property int rev: 0
    property bool dirty: false
    property bool rowHovered: false
    readonly property bool frozen: rowHovered || expanded
    // { address, path } of the menu the popup opens next
    property var menuRequest: null

    readonly property var pinnedIds: Plasmoid.configuration.pinned
    readonly property var hiddenIds: Plasmoid.configuration.hidden
    readonly property var ordered: {
        rev;
        return Rank.order(entries, Usage.all(), Date.now(), pinnedIds, hiddenIds);
    }
    readonly property var inlineItems: {
        rev;
        return Rank.inline(entries, Usage.all(), Date.now(), pinnedIds, hiddenIds, Plasmoid.configuration.inlineCount);
    }
    readonly property bool hasOverflow: ordered.length > inlineItems.length

    function changed() {
        if (frozen)
            dirty = true;
        else
            rev++;
    }
    onFrozenChanged: if (!frozen && dirty) {
        dirty = false;
        rev++;
    }
    onPinnedIdsChanged: rev++
    onHiddenIdsChanged: rev++

    function isPinned(entry) {
        return pinnedIds.indexOf(entry.itemId) >= 0;
    }
    function setPinned(entry, on) {
        const list = pinnedIds.filter(id => id !== entry.itemId);
        if (on)
            list.push(entry.itemId);
        Plasmoid.configuration.pinned = list;
    }

    function used(entry) {
        Usage.bump(entry.itemId);
    }

    // x, y in item coordinates; SNI wants the point on screen
    function activate(entry, item, x, y) {
        used(entry);
        expanded = false;
        if (entry.itemIsMenu) {
            openMenu(entry, item, x, y);
            return;
        }
        const p = item.mapToGlobal(x, y);
        Sni.click(entry.address, "Activate", p.x, p.y, ok => {
            if (!ok)
                openMenuAt(entry, p);
        });
    }
    function secondaryActivate(entry, item, x, y) {
        used(entry);
        expanded = false;
        const p = item.mapToGlobal(x, y);
        Sni.click(entry.address, "SecondaryActivate", p.x, p.y);
    }
    function openMenu(entry, item, x, y) {
        openMenuAt(entry, item.mapToGlobal(x, y));
    }
    // an item without a dbusmenu draws its own menu (ContextMenu); otherwise the popup shows it
    function openMenuAt(entry, p) {
        Sni.menuPath(entry.address, path => {
            if (path === "") {
                root.expanded = false;
                Sni.click(entry.address, "ContextMenu", p.x, p.y);
                return;
            }
            root.menuRequest = { address: entry.address, path: path };
            root.expanded = true;
        });
    }
    function scroll(entry, wheel) {
        Sni.scroll(entry.address, wheel.angleDelta.y, "vertical");
        Sni.scroll(entry.address, wheel.angleDelta.x, "horizontal");
    }

    function rebuild() {
        const list = [];
        for (let i = 0; i < trayItems.count; ++i)
            if (trayItems.objectAt(i))
                list.push(trayItems.objectAt(i));
        entries = list;
        changed();
    }

    Instantiator {
        id: trayItems
        model: SystemTray.StatusNotifierModel {}
        delegate: TrayEntry {
            onStatusChanged: root.changed()
        }
        onObjectAdded: Qt.callLater(root.rebuild)
        onObjectRemoved: Qt.callLater(root.rebuild)
    }

    readonly property var usageListener: () => root.changed()
    Component.onCompleted: Usage.listen(usageListener)
    Component.onDestruction: Usage.unlisten(usageListener)

    Plasmoid.status: entries.length > 0 ? PlasmaCore.Types.ActiveStatus : PlasmaCore.Types.PassiveStatus
    Plasmoid.icon: "preferences-desktop-notification"
    toolTipMainText: ""
    toolTipSubText: ""
    preferredRepresentation: compactRepresentation
    compactRepresentation: CompactRow {
        tray: root
    }
    fullRepresentation: TrayPopup {
        tray: root
    }
}
