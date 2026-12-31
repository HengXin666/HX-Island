// ShelfPage: the files dragged onto the island (references, not copies) as one strip of file tiles, five at a time
// (wheel or the side arrows for more). A tile shows the picture itself for an image, else the icon theme's mime icon,
// else a glyph with the extension badge; the name on up to two lines and its size (the full path in the tooltip). A tap
// selects, a double tap opens; the x on a tile removes it (the file stays). Dragging a tile out hands the selection
// (or that tile) to another app as text/uri-list; the island stays open while the drag is on.
//   ShelfPage { card: shelfCard; hub: Hub; keepOpen: view.keepOpen; onKeepOpenToggled: ...; onDraggingChanged: ... }
// card.items: [{ key: path, name, dir, url, exists, icon, art, ext, size }] (src/providers/shelf_provider.h)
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
    property int first: 0       // the leftmost tile shown
    property bool confirmClear: false
    readonly property var items: card.items || []
    readonly property var picked: items.filter(i => !!selected[i.key])
    readonly property int perPage: 5
    readonly property bool paged: items.length > perPage
    readonly property int maxFirst: Math.max(0, items.length - perPage)
    readonly property int shownFirst: Math.min(first, maxFirst)
    // picture, two name lines, the size line: from the font's own line heights, so no font cuts the size off
    readonly property int tileH: Math.ceil(57 + 2 * nameFont.height * 0.95 + 1 + metaFont.height + 6)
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
    function scroll(by) {
        first = Math.max(0, Math.min(maxFirst, shownFirst + by))
    }
    function sizeText(item) {
        if (item.exists === false)
            return "已移动"
        const b = item.size === undefined ? -1 : Number(item.size)
        if (b < 0)
            return item.icon === "folder" ? "文件夹" : ""
        const units = ["B", "KB", "MB", "GB", "TB"]
        let v = b, u = 0
        while (v >= 1024 && u < units.length - 1) {
            v /= 1024
            ++u
        }
        return (u === 0 || v >= 10 ? Math.round(v) : v.toFixed(1)) + " " + units[u]
    }
    // the extension's badge colour, the way a file manager tints a PDF or a sheet; others stay neutral
    function badgeColor(ext) {
        if (ext === "PDF")
            return "#e5484d"
        if (["DOC", "DOCX", "ODT", "RTF"].indexOf(ext) >= 0)
            return "#3e7bfa"
        if (["XLS", "XLSX", "ODS", "CSV"].indexOf(ext) >= 0)
            return "#2f9e62"
        if (["PPT", "PPTX", "ODP", "KEY"].indexOf(ext) >= 0)
            return "#e8772e"
        if (["ZIP", "7Z", "RAR", "TAR", "GZ", "XZ", "ZST"].indexOf(ext) >= 0)
            return "#8b6cf0"
        return Qt.rgba(1, 1, 1, 0.22)
    }

    FontMetrics { id: nameFont; font.pixelSize: Theme.fontCaption; font.weight: Font.DemiBold }
    FontMetrics { id: metaFont; font.pixelSize: Theme.fontCaption }
    Timer { id: clearTimer; interval: 3000; onTriggered: root.confirmClear = false } // only after a tap on 清空

    PageHeader {
        Layout.fillWidth: true
        icon: "package"
        title: root.card.title || "置物架"
        subtitle: root.picked.length ? "已选 " + root.picked.length + " 个, 拖出时一起带走"
                                     : root.items.length + " 个文件 · 拖到别的应用, 双击打开"
        KeepOpenButton { on: root.keepOpen; onClicked: root.keepOpenToggled() }
    }

    Item { // the strip: arrows only when there is more than one screen of tiles
        id: strip
        Layout.fillWidth: true
        implicitHeight: root.tileH
        readonly property int arrowW: root.paged ? 24 : 0
        readonly property real slot: (width - 2 * arrowW) / root.perPage

        Repeater {
            model: root.paged ? [-1, 1] : []
            Rectangle {
                required property int modelData
                readonly property bool can: modelData < 0 ? root.shownFirst > 0 : root.shownFirst < root.maxFirst
                x: modelData < 0 ? 0 : strip.width - width
                y: 22 - height / 2 + 8
                width: 22
                height: 22
                radius: 11
                color: arrowTap.pressed ? Qt.rgba(1, 1, 1, 0.2) : arrowHover.hovered && can ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.08)
                opacity: can ? 1 : 0.35
                Icon { anchors.centerIn: parent; name: parent.modelData < 0 ? "chevron-left" : "chevron-right"; size: 14; color: "#ffffff" }
                HoverHandler { id: arrowHover }
                TapHandler { id: arrowTap; enabled: parent.can; onTapped: root.scroll(parent.modelData * root.perPage) }
            }
        }

        Item {
            x: strip.arrowW
            width: strip.width - 2 * strip.arrowW
            height: parent.height
            clip: true
            Row {
                // fewer than a screen: centred, as the drop target was
                x: root.paged ? -root.shownFirst * strip.slot : (parent.width - root.items.length * strip.slot) / 2
                Behavior on x { NumberAnimation { duration: Theme.durBase; easing.type: Easing.OutCubic } }
                Repeater {
                    model: root.items
                    delegate: Item {
                        id: tile
                        objectName: "shelfRow"
                        required property var modelData
                        required property int index
                        readonly property bool on: !!root.selected[modelData.key]
                        readonly property bool missing: modelData.exists === false
                        readonly property bool hot: hover.hovered || on
                        // only the screen's tiles show: the ones sliding off fade instead of being cut at the arrows
                        readonly property bool inView: index >= root.shownFirst && index < root.shownFirst + root.perPage
                        width: strip.slot
                        height: root.tileH
                        opacity: inView ? 1 : 0
                        visible: opacity > 0
                        Behavior on opacity { NumberAnimation { duration: Theme.durBase } }

                        Rectangle { // the tile
                            id: face
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Math.min(parent.width - 4, 68)
                            height: parent.height
                            radius: Theme.radiusMd
                            color: tile.on ? Qt.rgba(1, 1, 1, 0.12) : hover.hovered ? Qt.rgba(1, 1, 1, 0.07) : "transparent"
                            border.width: tile.on ? 1 : 0
                            border.color: Theme.brand
                            Behavior on color { ColorAnimation { duration: Theme.durFast } }
                        }
                        Item { // the picture: thumbnail / mime icon, or a glyph on a plate with the extension
                            id: art
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 8
                            width: 44
                            height: 44
                            opacity: tile.missing ? 0.35 : 1
                            Rectangle {
                                anchors.fill: parent
                                visible: !pic.picture
                                radius: Theme.radiusMd
                                color: Qt.rgba(1, 1, 1, 0.08)
                            }
                            CardIcon {
                                id: pic
                                anchors.centerIn: parent
                                anchors.verticalCenterOffset: picture || ext.text === "" ? 0 : -5
                                icon: tile.modelData.art || tile.modelData.icon || "file"
                                size: picture ? 44 : 22
                                radius: 8
                            }
                            Rectangle {
                                visible: !pic.picture && ext.text !== ""
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 4
                                width: Math.min(parent.width - 6, ext.implicitWidth + 8)
                                height: 14
                                radius: 4
                                color: root.badgeColor(ext.text)
                                Text {
                                    id: ext
                                    anchors.centerIn: parent
                                    width: parent.width - 4
                                    horizontalAlignment: Text.AlignHCenter
                                    text: tile.modelData.ext || ""
                                    color: "#ffffff"
                                    font.pixelSize: 9
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }
                            }
                        }
                        Text {
                            id: name
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 57
                            width: face.width - 6
                            horizontalAlignment: Text.AlignHCenter
                            text: tile.modelData.name || ""
                            color: tile.missing ? Qt.rgba(1, 1, 1, 0.45) : "#ffffff"
                            font.pixelSize: Theme.fontCaption
                            font.weight: Font.DemiBold
                            font.strikeout: tile.missing
                            lineHeight: 0.95
                            wrapMode: Text.WrapAnywhere
                            elide: Text.ElideRight
                            maximumLineCount: 2
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.top: name.bottom
                            anchors.topMargin: 1
                            width: face.width - 6
                            horizontalAlignment: Text.AlignHCenter
                            text: root.sizeText(tile.modelData)
                            color: tile.missing ? Theme.warning : Qt.rgba(1, 1, 1, 0.5)
                            font.pixelSize: Theme.fontCaption
                            font.features: { "tnum": 1 }
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                        Icon { // selection mark
                            visible: tile.hot || root.picked.length > 0
                            x: face.x + 4
                            y: 4
                            name: tile.on ? "circle-check" : "circle-dot"
                            size: 14
                            color: tile.on ? Theme.brand : Qt.rgba(1, 1, 1, 0.35)
                        }
                        Rectangle { // remove from the shelf (the file stays)
                            visible: hover.hovered
                            x: face.x + face.width - width - 3
                            y: 3
                            width: 18
                            height: 18
                            radius: 9
                            color: removeBtn.hovered ? "#7a2a33" : Qt.rgba(0.24, 0.17, 0.19, 1)
                            GlyphButton {
                                id: removeBtn
                                anchors.centerIn: parent
                                iconName: "x"
                                size: 10
                                tip: "从置物架移除, 文件不动"
                                onClicked: root.run("remove", [tile.modelData])
                            }
                        }

                        HoverHandler { id: hover; cursorShape: tile.missing ? Qt.ArrowCursor : Qt.OpenHandCursor }
                        TapHandler {
                            onTapped: root.toggle(tile.modelData.key)
                            onDoubleTapped: if (!tile.missing) root.run("open", [tile.modelData])
                        }
                        B.ToolTip.visible: hover.hovered && !drag.active
                        B.ToolTip.delay: 700
                        B.ToolTip.text: (tile.modelData.dir ? tile.modelData.dir + "/" : "") + (tile.modelData.name || "")
                        DragHandler { id: drag; target: null; enabled: !tile.missing }
                        Drag.active: drag.active
                        Drag.dragType: Drag.Automatic
                        Drag.supportedActions: Qt.CopyAction | Qt.LinkAction
                        Drag.proposedAction: Qt.CopyAction
                        Drag.mimeData: ({ "text/uri-list": root.uriList(tile.on ? root.picked : [tile.modelData]) })
                        Drag.onDragStarted: root.dragging = true
                        Drag.onDragFinished: root.dragging = false
                    }
                }
            }
        }
        WheelHandler { // a screen of tiles holds the wheel; with one screen it switches pages as elsewhere
            enabled: root.paged
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            property real acc: 0
            onWheel: event => {
                acc += Math.abs(event.angleDelta.x) > Math.abs(event.angleDelta.y) ? event.angleDelta.x : event.angleDelta.y
                if (Math.abs(acc) >= 120) {
                    root.scroll(acc < 0 ? 1 : -1)
                    acc = 0
                }
            }
        }
    }

    RowLayout { // where we are in the strip, or the selection's actions; 清空 asks once more
        Layout.fillWidth: true
        Layout.minimumHeight: 26
        spacing: Theme.space1
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 40
            text: root.paged ? (root.shownFirst + 1) + "–" + Math.min(root.items.length, root.shownFirst + root.perPage)
                               + " / " + root.items.length + " · 滚轮翻看"
                : root.picked.length ? "" : "只记位置, 不复制文件"
            color: Qt.rgba(1, 1, 1, 0.45)
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        GlyphButton {
            visible: root.picked.length > 0
            text: "取消"; size: Theme.fontSmall; color: Qt.rgba(1, 1, 1, 0.55)
            onClicked: root.selected = ({})
        }
        GlyphButton {
            visible: root.picked.length > 0
            text: "移除"; size: Theme.fontSmall; color: "#ff6b6b"
            onClicked: root.run("remove", root.picked)
        }
        GlyphButton {
            visible: root.picked.length > 0
            text: "定位"; size: Theme.fontSmall
            onClicked: root.run("reveal", root.picked.filter(i => i.exists !== false))
        }
        GlyphButton {
            visible: root.picked.length > 0
            text: "打开"; size: Theme.fontSmall; filled: true
            onClicked: root.run("open", root.picked.filter(i => i.exists !== false))
        }
        B.AbstractButton {
            id: clearBtn
            visible: root.picked.length === 0
            implicitWidth: clearLabel.implicitWidth + 2 * Theme.space3
            implicitHeight: 24
            hoverEnabled: true
            Accessible.name: clearLabel.text
            background: Rectangle {
                radius: height / 2
                color: root.confirmClear ? (clearBtn.hovered ? "#a3303b" : "#86242e")
                                         : clearBtn.hovered ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.08)
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
            }
            contentItem: Text {
                id: clearLabel
                text: root.confirmClear ? "确认清空" : "清空"
                color: "#ffffff"
                font.pixelSize: Theme.fontSmall
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            B.ToolTip.visible: hovered
            B.ToolTip.delay: 600
            B.ToolTip.text: root.confirmClear ? "再点一次清空置物架, 文件本身不动" : "清空置物架"
            onClicked: {
                if (root.confirmClear) {
                    clearTimer.stop()
                    root.confirmClear = false
                    root.hub.activate(root.card.id, "clear")
                } else {
                    root.confirmClear = true
                    clearTimer.restart()
                }
            }
        }
    }
}
