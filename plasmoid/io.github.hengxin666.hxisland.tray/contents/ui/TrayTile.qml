// One item in the popup grid: its icon over its name, Plasma's list highlight under the pointer or keyboard focus.
// Left click Activate, middle SecondaryActivate, right click (or the Menu key) its menu, wheel Scroll
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

PlasmaCore.ToolTipArea {
    id: tile
    required property var entry
    required property var tray
    property bool current: false
    signal menuRequested(Item item, real x, real y)

    mainText: entry.subtitle !== "" ? entry.title : ""
    subText: entry.subtitle
    textFormat: Text.PlainText

    PlasmaExtras.Highlight {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing / 2
        hovered: true
        pressed: mouse.pressed
        opacity: mouse.containsMouse || tile.current ? 1 : 0
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.shortDuration }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing
        Item {
            Layout.fillHeight: true
        }
        Kirigami.Icon {
            id: icon
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
            source: tile.entry.icon
            active: mouse.containsMouse || tile.current
            opacity: tile.entry.status === PlasmaCore.Types.PassiveStatus ? 0.5 : 1
            scale: mouse.pressed ? 0.9 : 1
            Behavior on scale {
                NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
            }
            AttentionDot {
                anchors.horizontalCenter: parent.right
                anchors.verticalCenter: parent.top
                anchors.horizontalCenterOffset: -2
                anchors.verticalCenterOffset: 2
                on: tile.entry.status === PlasmaCore.Types.NeedsAttentionStatus
            }
        }
        PlasmaComponents.Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: tile.entry.title
            elide: Text.ElideRight
            maximumLineCount: 1
            font: Kirigami.Theme.smallFont
            opacity: tile.entry.status === PlasmaCore.Types.PassiveStatus ? 0.6 : 1
        }
        Item {
            Layout.fillHeight: true
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
        Accessible.name: tile.entry.title
        Accessible.role: Accessible.Button
        onClicked: m => {
            if (m.button === Qt.RightButton)
                tile.menuRequested(mouse, m.x, m.y);
            else if (m.button === Qt.MiddleButton)
                tile.tray.secondaryActivate(tile.entry, mouse, m.x, m.y);
            else
                tile.tray.activate(tile.entry, mouse, m.x, m.y);
        }
        onWheel: w => tile.tray.scroll(tile.entry, w)
    }
    function activateNow() {
        tray.activate(entry, mouse, width / 2, height / 2);
    }
    function menuNow() {
        menuRequested(mouse, width / 2, height / 2);
    }
}
