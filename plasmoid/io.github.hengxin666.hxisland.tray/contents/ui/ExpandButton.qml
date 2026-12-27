// Opens and closes the popup. A grid icon, not an arrow, so it never looks like the ^ of Plasma's own tray next to
// it; it stays highlighted while the popup is open. An item asking for attention joins the panel row instead
// (rank.js), so nothing behind this button waits unseen
import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami

PlasmaCore.ToolTipArea {
    id: button
    required property var tray
    property int iconSize: Kirigami.Units.iconSizes.smallMedium
    mainText: tray.expanded ? i18n("收起") : i18n("全部托盘图标")
    location: Plasmoid.location

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        activeFocusOnTab: true
        Accessible.name: button.mainText
        Accessible.role: Accessible.Button
        onClicked: button.tray.expanded = !button.tray.expanded
        Keys.onPressed: e => {
            if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) {
                button.tray.expanded = !button.tray.expanded;
                e.accepted = true;
            }
        }
    }
    Kirigami.Icon {
        id: glyph
        anchors.centerIn: parent
        width: Math.round(button.iconSize * 0.75)
        height: width
        active: mouse.containsMouse || mouse.activeFocus || button.tray.expanded
        source: "view-app-grid-symbolic"
        scale: button.tray.expanded ? 0.85 : 1
        Behavior on scale {
            NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.InOutCubic }
        }
    }
}
