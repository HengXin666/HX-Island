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
    property var clipCard: ({})  // the 剪贴板 tab's card (clip provider); 岛仔 shows both on one page
    property int tab: 0          // 0 置物架, 1 剪贴板 (daozai src/pages.rs:800 shelf_tabs)
    property QtObject hub
    // page contract (ROUTE.md): 419 wide, 岛仔's height, nothing drawn above the header band; the top bar shows these
    width: 419
    implicitHeight: 140
    readonly property string pageTitle: "置物架"
    readonly property string pageTitleAccent: ""
    readonly property color pageTitleAccentColor: "#ffffff"
    // the top bar puts headerTitle where the title goes (the 置物架 | 剪贴板 pill) and headerActions in the right band
    readonly property Component headerTitle: Component { ShelfTabs { current: root.tab; onPicked: tab => root.tab = tab } }
    readonly property Component headerActions: Component { KeepOpenButton { on: root.keepOpen; onClicked: root.keepOpenToggled() } }
    property bool keepOpen: false
    property bool dragging: false
    property var selected: ({}) // key -> true
    property int first: 0       // the leftmost tile shown
    property bool confirmClear: false
    readonly property var items: card.items || []
    readonly property var picked: items.filter(i => !!selected[i.key])
    readonly property int perPage: 5
    // 岛仔 values, copied literally (default skin 经典黑)
    readonly property real shelfSlot: 68               // daozai src/pages.rs:31 SHELF_SLOT
    readonly property real tileW: 62                   // daozai src/pages.rs:1032 hit_drag(x-31,30,62,78)
    readonly property real tileR: 10                   // daozai src/pages.rs:1062 radius 10
    readonly property real iconSize: 36                // daozai src/pages.rs:1068 file_icon_at(..,36)
    readonly property color blue: "#3eacf8"            // daozai src/theme.rs:15 BLUE
    readonly property color gray: "#b2b2ba"            // daozai src/theme.rs:27 GRAY
    readonly property color dim: "#8e8e99"             // daozai src/theme.rs:28 DIM
    readonly property color btn: "#28282b"             // daozai src/theme.rs:29 BTN
    readonly property color btnHover: "#38383c"        // daozai src/theme.rs:30 BTN_HOVER
    readonly property color removeBg: "#37282e"        // daozai src/pages.rs:1111 rgb(55,40,46)
    readonly property real small: 11                   // daozai src/theme.rs:68 size::SMALL
    readonly property real tiny: 10                    // daozai src/theme.rs:69 size::TINY
    readonly property bool paged: items.length > perPage
    readonly property int maxFirst: Math.max(0, items.length - perPage)
    readonly property int shownFirst: Math.min(first, maxFirst)
    // picture, two name lines, the size line: from the font's own line heights, so no font cuts the size off
    readonly property int tileH: 78                     // daozai src/pages.rs:1032
    signal keepOpenToggled()
    signal tabRequested(int tab) // 0 置物架, 1 剪贴板 (岛仔 shelf_tabs)
    spacing: 1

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

    // 岛仔's header pill 置物架 | 剪贴板 (daozai src/pages.rs:800 shelf_tabs): 21 high, BTN, the current tab on a
    // 17 high gray-88 capsule, 12 px bold labels each text width + 14; the header's own buttons follow on the right.
    component ShelfTabs: RowLayout {
        id: tabs
        property int current: 0
        signal picked(int tab)
        implicitHeight: 26
        spacing: 0
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: tabRow.implicitWidth + 4      // daozai src/pages.rs:804 sum + 4
            implicitHeight: 21                           // daozai src/pages.rs:806
            radius: 10.5
            color: "#28282b"                             // daozai src/theme.rs:29 BTN
            Row {
                id: tabRow
                x: 2
                anchors.verticalCenter: parent.verticalCenter
                Repeater {
                    model: ["置物架", "剪贴板"]
                    Item {
                        required property string modelData
                        required property int index
                        readonly property bool sel: tabs.current === index
                        width: lbl.implicitWidth + 14            // daozai src/pages.rs:803
                        height: 17
                        Rectangle {
                            anchors.fill: parent
                            radius: 8.5
                            color: parent.sel ? "#585858" : Qt.rgba(1, 1, 1, tabHover.hovered ? 18 / 255 : 0) // pages.rs:814-816
                        }
                        Text {
                            id: lbl
                            anchors.centerIn: parent
                            text: parent.modelData
                            color: parent.sel ? "#ffffff" : "#b2b2ba"
                            font.pixelSize: 12
                            font.weight: Font.Bold
                        }
                        HoverHandler { id: tabHover }
                        TapHandler { onTapped: if (!parent.sel) tabs.picked(parent.index) }
                    }
                }
            }
        }
        Item { Layout.fillWidth: true }
    }

    Timer { id: clearTimer; interval: 3000; onTriggered: root.confirmClear = false } // only after a tap on 清空

    ClipPage { // the 剪贴板 tab: 岛仔 card (42,31,335,93)
        visible: root.tab === 1
        embedded: true
        Layout.fillWidth: true
        Layout.topMargin: 31
        Layout.leftMargin: 42
        Layout.rightMargin: 42
        card: root.clipCard || ({})
        hub: root.hub
    }

    Item { // 岛仔's empty shelf: a dashed box, the tray, two lines
        visible: root.tab === 0 && root.items.length === 0
        Layout.fillWidth: true
        Layout.topMargin: 32
        Layout.leftMargin: 42
        Layout.rightMargin: 42
        implicitHeight: 91                              // daozai src/pages.rs:893 dashed(42,32,335,91,12)
        Canvas {
            anchors.fill: parent
            onPaint: {
                const g = getContext("2d"); g.reset()
                g.strokeStyle = "#464646"; g.lineWidth = 1.2; g.setLineDash([4, 3])
                g.beginPath(); g.roundedRect(0.6, 0.6, width - 1.2, height - 1.2, 12, 12); g.stroke()
            }
        }
        Icon { x: (parent.width - width) / 2; y: 14; name: "package"; size: 28; color: "#c8c8c8" }
        Text { x: 0; width: parent.width; y: 52; horizontalAlignment: Text.AlignHCenter; text: "把文件拖到这儿"
               color: "#ffffff"; font.pixelSize: 12; font.weight: Font.DemiBold }
        Text { x: 0; width: parent.width; y: 69; horizontalAlignment: Text.AlignHCenter; text: "只记位置，不复制文件 · 点一下打开"
               color: root.gray; font.pixelSize: root.tiny }
    }

    Item { // the strip: arrows only when there is more than one screen of tiles
        id: strip
        visible: root.tab === 0 && root.items.length > 0
        Layout.fillWidth: true
        Layout.topMargin: 30                             // daozai src/pages.rs:1032 tiles at y 30
        Layout.leftMargin: 36
        Layout.rightMargin: 36
        implicitHeight: root.tileH
        readonly property int arrowW: 0 // 岛仔 has no strip arrows: ‹ › are the frame's page arrows, the wheel scrolls (pages.rs:855)
        readonly property real slot: Math.min(root.shelfSlot, (width - 2 * arrowW) / root.perPage)

        Repeater {
            model: []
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
                x: (parent.width - Math.min(root.items.length, root.perPage) * strip.slot) / 2 - root.shownFirst * strip.slot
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
                            width: Math.min(parent.width - 2, root.tileW)
                            height: parent.height
                            radius: root.tileR
                            color: hover.hovered ? Qt.rgba(1, 1, 1, 16 / 255) : "transparent" // daozai src/pages.rs:1064
                            border.width: tile.on ? 1 : 0
                            border.color: root.blue                                              // daozai src/pages.rs:1094
                            Behavior on color { ColorAnimation { duration: Theme.durFast } }
                        }
                        Item { // the picture: thumbnail / mime icon, or a glyph on a plate with the extension
                            id: art
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 4 - (hover.hovered ? 2 : 0) // icon centre 22 below the tile top, lifts 2 on hover (pages.rs:1067)
                            width: root.iconSize
                            height: root.iconSize
                            Behavior on y { NumberAnimation { duration: 120 } }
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
                                size: picture ? root.iconSize : 20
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
                            y: 46                      // daozai src/pages.rs:1071 baseline 86 (tile top 30)
                            width: root.tileW - 2
                            horizontalAlignment: Text.AlignHCenter
                            text: tile.modelData.name || ""
                            color: "#ffffff"                // 岛仔: name stays white, 「已移动」 says the rest
                            font.pixelSize: root.small
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 61                      // daozai src/pages.rs:1073 baseline 99
                            width: root.tileW - 2
                            horizontalAlignment: Text.AlignHCenter
                            text: root.sizeText(tile.modelData)
                            color: root.gray
                            font.pixelSize: root.tiny
                            font.features: { "tnum": 1 }
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                        Rectangle { // selection: ring, or a blue disc with a check (daozai src/pages.rs:1095-1098, x+22, y 39)
                            visible: root.picked.length > 0
                            x: parent.width / 2 + 22 - width / 2
                            y: 9 - height / 2
                            width: tile.on ? 14 : 13
                            height: width
                            radius: width / 2
                            color: tile.on ? root.blue : "transparent"
                            border.width: tile.on ? 0 : 1.2
                            border.color: root.gray
                            Icon { visible: tile.on; anchors.centerIn: parent; name: "check"; size: 10; color: "#ffffff" }
                        }
                        Rectangle { // remove from the shelf, the file stays (daozai src/pages.rs:1109-1112: x+23.5, y 39, r 7.5)
                            visible: root.picked.length === 0
                            x: parent.width / 2 + 23.5 - width / 2
                            y: 9 - height / 2
                            width: 15
                            height: 15
                            radius: 7.5
                            color: root.removeBg
                            GlyphButton {
                                id: removeBtn
                                anchors.centerIn: parent
                                iconName: "x"
                                size: 9
                                color: "#ffffff"
                                tip: "从置物架移除，保留原文件"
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
        Layout.minimumHeight: 17
        Layout.leftMargin: 36
        Layout.rightMargin: 42                           // 清空 capsule right edge x 377 (pages.rs:869)
        visible: root.tab === 0 && root.items.length > 0
        spacing: Theme.space1
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 40
            horizontalAlignment: Text.AlignHCenter
            text: root.paged ? (root.shownFirst + 1) + "–" + Math.min(root.items.length, root.shownFirst + root.perPage)
                               + " / " + root.items.length + " · 滚轮查看" : ""   // daozai src/pages.rs:855
            color: root.dim
            font.pixelSize: 11 // 岛仔 10.5 (pixelSize is whole)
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
            implicitWidth: clearLabel.implicitWidth + 16     // daozai src/pages.rs:864 text_w + 16
            implicitHeight: 17                                // daozai src/pages.rs:870 capsule h 17
            hoverEnabled: true
            Accessible.name: clearLabel.text
            background: Rectangle {
                radius: height / 2
                color: root.confirmClear ? (clearBtn.hovered ? "#96222c" : "#781c24") // pages.rs:865-866
                                         : clearBtn.hovered ? root.btnHover : root.btn
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
            }
            contentItem: Text {
                id: clearLabel
                text: root.confirmClear ? "确认" : "清空"
                color: "#ffffff"
                font.pixelSize: root.small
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
    Item { Layout.fillHeight: true }
}
