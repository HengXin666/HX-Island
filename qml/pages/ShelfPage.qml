// ShelfPage: the files dragged onto the island (references, not copies). A tap selects, a double tap opens; each row
// has open, show in the file manager and remove (the file itself stays). Dragging a row out hands the selection (or
// that row) to another app as text/uri-list; the island stays open while the drag is on.
//   ShelfPage { card: shelfCard; hub: Hub; keepOpen: view.keepOpen; onKeepOpenToggled: ...; onDraggingChanged: ... }
// card.items: [{ key: path, name, dir, url, exists, icon }] (src/providers/shelf_provider.h)
import QtQuick
import QtQuick.Controls.Basic as B
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    objectName: "shelfPage"
    property var card
    property QtObject hub
    property bool keepOpen: false
    property bool dragging: false
    property var selected: ({}) // key -> true
    readonly property var items: card.items || []
    readonly property var picked: items.filter(i => !!selected[i.key])
    readonly property int rowH: 44
    signal keepOpenToggled()
    spacing: Theme.space2

    function toggle(key) {
        const next = Object.assign({}, selected)
        if (next[key])
            delete next[key]
        else
            next[key] = true
        selected = next
    }
    function run(verb, list) {
        if (list.length)
            hub.activate(card.id, verb + ":" + list.map(i => i.key).join("\n"))
        if (verb === "remove")
            selected = ({})
    }
    function uriList(list) {
        return list.filter(i => i.exists !== false).map(i => i.url).join("\r\n")
    }

    PageHeader {
        Layout.fillWidth: true
        icon: "package"
        title: root.card.title || "置物架"
        subtitle: root.picked.length ? "已选 " + root.picked.length + " 个, 拖出时一起带走" : root.card.subtitle || ""
        KeepOpenButton { on: root.keepOpen; onToggled: root.keepOpenToggled() }
    }
    ListView {
        id: list
        Layout.fillWidth: true
        implicitHeight: Math.min(count, 5) * root.rowH
        clip: true
        interactive: count > 5
        boundsBehavior: Flickable.StopAtBounds
        model: root.items
        B.ScrollBar.vertical: ScrollBar { visible: list.count > 5 }
        delegate: Item {
            id: row
            objectName: "shelfRow"
            required property var modelData
            readonly property bool on: !!root.selected[modelData.key]
            readonly property bool missing: modelData.exists === false
            width: list.width
            height: root.rowH
            Rectangle {
                anchors.fill: parent
                anchors.topMargin: 2
                anchors.bottomMargin: 2
                radius: 10
                color: row.on ? Qt.rgba(1, 1, 1, 0.12) : hover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 4
                spacing: Theme.space2
                Icon {
                    name: row.on ? "circle-check" : "circle-dot"
                    size: 15
                    color: row.on ? Theme.brand : Qt.rgba(1, 1, 1, 0.3)
                }
                Icon { name: row.modelData.icon || "file"; size: 18; color: "#ffffff"; opacity: row.missing ? 0.4 : 1 }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: row.modelData.name || ""
                        color: row.missing ? Qt.rgba(1, 1, 1, 0.4) : "#ffffff"
                        font.pixelSize: Theme.fontBody
                        font.strikeout: row.missing
                        elide: Text.ElideMiddle
                    }
                    Text {
                        Layout.fillWidth: true
                        text: row.missing ? "已不在原处" : row.modelData.dir || ""
                        color: row.missing ? Theme.warning : Qt.rgba(1, 1, 1, 0.5)
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideMiddle
                    }
                }
                Row {
                    visible: hover.hovered || row.on
                    spacing: 0
                    GlyphButton { iconName: "external-link"; size: 15; tip: "打开"; enabled: !row.missing; onClicked: root.run("open", [row.modelData]) }
                    GlyphButton { iconName: "folder-open"; size: 15; tip: "在文件管理器中显示"; enabled: !row.missing; onClicked: root.run("reveal", [row.modelData]) }
                    GlyphButton { iconName: "x"; size: 15; tip: "从置物架移除 (文件不删)"; onClicked: root.run("remove", [row.modelData]) }
                }
            }
            HoverHandler { id: hover; cursorShape: row.missing ? Qt.ArrowCursor : Qt.OpenHandCursor }
            TapHandler {
                onTapped: root.toggle(row.modelData.key)
                onDoubleTapped: if (!row.missing) root.run("open", [row.modelData])
            }
            DragHandler { id: drag; target: null; enabled: !row.missing }
            Drag.active: drag.active
            Drag.dragType: Drag.Automatic
            Drag.supportedActions: Qt.CopyAction | Qt.LinkAction
            Drag.proposedAction: Qt.CopyAction
            Drag.mimeData: ({ "text/uri-list": root.uriList(row.on ? root.picked : [row.modelData]) })
            Drag.onDragStarted: root.dragging = true
            Drag.onDragFinished: root.dragging = false
        }
    }
    RowLayout { // the selection's actions
        Layout.fillWidth: true
        visible: root.picked.length > 0
        spacing: 2
        GlyphButton { text: "取消选择"; size: Theme.fontSmall; color: Qt.rgba(1, 1, 1, 0.5); onClicked: root.selected = ({}) }
        Item { Layout.fillWidth: true }
        GlyphButton { text: "移除"; size: Theme.fontSmall; color: "#ff6b6b"; onClicked: root.run("remove", root.picked) }
        GlyphButton { text: "定位"; size: Theme.fontSmall; onClicked: root.run("reveal", root.picked.filter(i => i.exists !== false)) }
        GlyphButton { text: "打开"; size: Theme.fontSmall; filled: true; onClicked: root.run("open", root.picked.filter(i => i.exists !== false)) }
    }
}
