// One tray item on the panel: left click Activate (the menu for menu-only items), middle SecondaryActivate, right
// click the item's menu, wheel Scroll. Passive items are dimmed, NeedsAttention gets a dot. Tooltip as Plasma's
import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami

PlasmaCore.ToolTipArea {
    id: cell
    required property var entry
    required property var tray
    property int iconSize: Kirigami.Units.iconSizes.smallMedium

    mainText: entry.title
    subText: entry.subtitle
    textFormat: Text.PlainText
    location: Plasmoid.location

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
        activeFocusOnTab: true
        Accessible.name: cell.entry.title
        Accessible.role: Accessible.Button
        onClicked: m => {
            if (m.button === Qt.RightButton)
                cell.tray.openMenu(cell.entry, mouse, m.x, m.y);
            else if (m.button === Qt.MiddleButton)
                cell.tray.secondaryActivate(cell.entry, mouse, m.x, m.y);
            else
                cell.tray.activate(cell.entry, mouse, m.x, m.y);
        }
        onWheel: w => cell.tray.scroll(cell.entry, w)
        Keys.onPressed: e => {
            if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space)
                cell.tray.activate(cell.entry, mouse, width / 2, height / 2);
            else if (e.key === Qt.Key_Menu)
                cell.tray.openMenu(cell.entry, mouse, width / 2, height / 2);
            else
                return;
            e.accepted = true;
        }
    }

    Kirigami.Icon {
        id: icon
        anchors.centerIn: parent
        width: cell.iconSize
        height: cell.iconSize
        source: cell.entry.icon
        active: mouse.containsMouse || mouse.activeFocus
        opacity: cell.entry.status === PlasmaCore.Types.PassiveStatus ? 0.5 : 1
        scale: mouse.pressed ? 0.88 : 1
        Behavior on scale {
            NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
        }
    }
    AttentionDot {
        anchors.horizontalCenter: icon.right
        anchors.verticalCenter: icon.top
        on: cell.entry.status === PlasmaCore.Types.NeedsAttentionStatus
    }
}
