// The popup's first page: a header with the count and the settings button, then every item as a tile. Arrow keys
// move between tiles, Return activates, the Menu key opens the item's menu
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: page
    required property var tray
    property int columns: 4
    property int tileWidth: 80
    property int tileHeight: 64
    signal menuRequested(var entry, Item item, real x, real y)
    readonly property int rows: Math.ceil(tray.ordered.length / columns)
    implicitHeight: header.implicitHeight + spacing + (tray.ordered.length ? rows * tileHeight : empty.implicitHeight)
                    + Kirigami.Units.largeSpacing
    spacing: Kirigami.Units.smallSpacing

    RowLayout {
        id: header
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.smallSpacing
        Layout.topMargin: Kirigami.Units.smallSpacing
        PlasmaExtras.Heading {
            level: 4
            text: i18n("托盘")
        }
        PlasmaComponents.Label {
            Layout.fillWidth: true
            text: page.tray.ordered.length > 0 ? i18np("%1 项", "%1 项", page.tray.ordered.length) : ""
            opacity: 0.6
        }
        PlasmaComponents.ToolButton {
            icon.name: "configure"
            display: PlasmaComponents.AbstractButton.IconOnly
            text: i18n("设置常用项")
            onClicked: Plasmoid.internalAction("configure").trigger()
            PlasmaComponents.ToolTip.text: text
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }

    GridView {
        id: grid
        visible: page.tray.ordered.length > 0
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: page.columns * page.tileWidth
        Layout.fillHeight: true
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        cellWidth: page.tileWidth
        cellHeight: page.tileHeight
        interactive: contentHeight > height
        clip: interactive
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: true
        focus: true
        currentIndex: -1
        model: page.tray.ordered
        delegate: TrayTile {
            required property var modelData
            required property int index
            entry: modelData
            tray: page.tray
            width: grid.cellWidth
            height: grid.cellHeight
            current: GridView.isCurrentItem && grid.activeFocus
            onMenuRequested: (item, x, y) => page.menuRequested(modelData, item, x, y)
        }
        add: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration }
        }
        displaced: Transition {
            NumberAnimation { properties: "x,y"; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
        PlasmaComponents.ScrollBar.vertical: PlasmaComponents.ScrollBar {}
        Keys.onPressed: e => {
            if (!currentItem)
                return;
            if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space)
                currentItem.activateNow();
            else if (e.key === Qt.Key_Menu)
                currentItem.menuNow();
            else
                return;
            e.accepted = true;
        }
    }

    PlasmaExtras.PlaceholderMessage {
        id: empty
        visible: page.tray.ordered.length === 0
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.largeSpacing * 2
        iconName: "preferences-desktop-notification"
        text: i18n("托盘里没有图标")
        explanation: i18n("应用在托盘放图标后会出现在这里")
    }
}
