// PinnedTrayIcon: one pinned tray item on the idle pill (IslandSurface): its icon, its brand or glyph look, else
// its initial as in the drawer. Tapping it activates the item.
import QtQuick
import HxUi

Item {
    id: root
    required property var item // a tray item: iconSource, look, initial, key
    signal activated(string key)
    width: 20; height: 20
    Image { anchors.fill: parent; visible: root.item.iconSource !== ""; source: root.item.iconSource; sourceSize: Qt.size(40, 40); fillMode: Image.PreserveAspectFit }
    BrandIcon { anchors.fill: parent; visible: root.item.iconSource === "" && root.item.look.startsWith("brand:"); brand: root.item.look.slice(6); size: 18; colored: true }
    Icon { anchors.centerIn: parent; visible: root.item.iconSource === "" && root.item.look.startsWith("glyph:"); name: root.item.look.slice(6); size: 17; color: "#ffffff" }
    Rectangle { // no icon draws: the initial, as in the drawer
        anchors.fill: parent; radius: 10
        visible: root.item.iconSource === "" && root.item.look === ""
        color: Qt.rgba(1, 1, 1, 0.16)
        Text { anchors.centerIn: parent; text: root.item.initial || ""; textFormat: Text.PlainText; color: "#ffffff"; font.pixelSize: 11; font.weight: Font.DemiBold }
    }
    TapHandler { onTapped: root.activated(root.item.key) }
}
