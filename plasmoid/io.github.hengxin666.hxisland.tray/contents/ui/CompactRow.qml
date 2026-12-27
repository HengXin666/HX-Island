// The panel part: the inline items, then the expand button when the popup holds more. Lays out along the panel
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami

Item {
    id: row
    required property var tray
    readonly property bool vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property int iconSize: Kirigami.Units.iconSizes.smallMedium
    readonly property int cell: iconSize + Kirigami.Units.smallSpacing * 3
    readonly property int cells: tray.inlineItems.length + (expander.visible ? 1 : 0)
    readonly property int length: Math.max(1, cells) * cell

    Layout.minimumWidth: vertical ? 0 : length
    Layout.maximumWidth: vertical ? Infinity : length
    Layout.preferredWidth: vertical ? -1 : length
    Layout.minimumHeight: vertical ? length : 0
    Layout.maximumHeight: vertical ? length : Infinity
    Layout.preferredHeight: vertical ? length : -1

    HoverHandler {
        onHoveredChanged: row.tray.rowHovered = hovered
    }

    Grid {
        anchors.centerIn: parent
        columns: row.vertical ? 1 : row.cells
        rows: row.vertical ? row.cells : 1
        move: Transition {
            NumberAnimation { properties: "x,y"; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
        Repeater {
            model: row.tray.inlineItems
            TrayCell {
                required property var modelData
                entry: modelData
                tray: row.tray
                width: row.vertical ? row.width : row.cell
                height: row.vertical ? row.cell : row.height
                iconSize: row.iconSize
            }
        }
        ExpandButton {
            id: expander
            visible: row.tray.hasOverflow || row.tray.inlineItems.length === 0
            tray: row.tray
            width: row.vertical ? row.width : row.cell
            height: row.vertical ? row.cell : row.height
            iconSize: row.iconSize
        }
    }
}
