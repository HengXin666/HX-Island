// One level of an item's dbusmenu: a header (Back, the item, and on the top level the pin toggle), then the
// entries. Choosing an entry emits triggered, an entry with children emits submenu
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: page
    required property var tray
    property var entry
    property var node
    property bool topLevel: true
    signal back
    signal submenu(var node)
    signal triggered(var node)

    readonly property var entries: node ? node.children : []
    readonly property bool anyIcon: entries.some(e => e.iconName !== "")
    readonly property bool anyToggle: entries.some(e => e.toggle !== "")
    readonly property bool pinned: entry ? tray.pinnedIds.indexOf(entry.itemId) >= 0 : false
    implicitHeight: header.implicitHeight + Kirigami.Units.smallSpacing * 2 + 1 + list.contentHeight + Kirigami.Units.largeSpacing
    spacing: Kirigami.Units.smallSpacing
    Keys.onEscapePressed: e => {
        page.back();
        e.accepted = true;
    }
    Keys.onLeftPressed: page.back()
    Component.onCompleted: list.forceActiveFocus()

    RowLayout {
        id: header
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.smallSpacing
        Layout.rightMargin: Kirigami.Units.smallSpacing
        Layout.topMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.ToolButton {
            icon.name: "go-previous"
            display: PlasmaComponents.AbstractButton.IconOnly
            text: i18n("返回")
            onClicked: page.back()
        }
        Kirigami.Icon {
            visible: page.topLevel
            Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
            Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
            source: page.entry ? page.entry.icon : ""
        }
        PlasmaExtras.Heading {
            Layout.fillWidth: true
            level: 4
            elide: Text.ElideRight
            text: page.topLevel ? (page.entry ? page.entry.title : "") : page.node.label
        }
        PlasmaComponents.ToolButton {
            visible: page.topLevel
            icon.name: "window-pin"
            display: PlasmaComponents.AbstractButton.IconOnly
            text: page.pinned ? i18n("已固定在面板上, 点一下取消") : i18n("固定在面板上")
            checkable: true
            checked: page.pinned
            onToggled: page.tray.setPinned(page.entry, checked)
            PlasmaComponents.ToolTip.text: text
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }
    Kirigami.Separator {
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
    }
    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: Kirigami.Units.smallSpacing
        Layout.rightMargin: Kirigami.Units.smallSpacing
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        clip: interactive
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: true
        currentIndex: -1
        model: page.entries
        delegate: MenuRow {
            required property var modelData
            required property int index
            width: ListView.view.width
            node: modelData
            iconColumn: page.anyIcon
            toggleColumn: page.anyToggle
            current: ListView.isCurrentItem && ListView.view.activeFocus
            onChosen: modelData.submenu ? page.submenu(modelData) : page.triggered(modelData)
        }
        Keys.onPressed: e => {
            const n = currentItem ? currentItem.node : null;
            if (!n || n.separator || !n.enabled)
                return;
            if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space || (e.key === Qt.Key_Right && n.submenu))
                n.submenu ? page.submenu(n) : page.triggered(n);
            else
                return;
            e.accepted = true;
        }
        PlasmaComponents.ScrollBar.vertical: PlasmaComponents.ScrollBar {}
    }
    PlasmaComponents.Label {
        visible: page.entries.length === 0
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.largeSpacing
        horizontalAlignment: Text.AlignHCenter
        text: i18n("这个菜单是空的")
        opacity: 0.6
    }
}
