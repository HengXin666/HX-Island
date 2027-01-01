// WbShelf: the workbench's 置物架 section, as 岛仔's shelf (daozai README shelf): five file tiles across the whole
// width (picture or icon with its extension, the x on its corner, name, size or 已移动), the wheel scrolls them; on
// the switch's line at the right the count with 清空 (a second tap confirms) and 保持展开, or, with files picked,
// 打开 / 定位 / 移除. A tap picks, a double tap opens, the x removes
// from the shelf (the file stays); dragging a tile out hands it (or everything picked) to another app as
// text/uri-list, and the island stays open while the drag is on. Files are dropped on the island itself
// (IslandSurface's ShelfDropArea), whichever page is shown.
//   WbShelf { wb: page; card: shelfCard }   card.items: src/providers/shelf_provider.h
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

import "workbench.js" as Wb

Item {
    id: root
    objectName: "shelfPage"
    required property Item wb
    property var card: null
    property bool dragging: false
    property var selected: ({}) // key -> true
    property bool confirmClear: false
    readonly property var items: card ? card.items || [] : []
    readonly property var picked: items.filter(i => !!selected[i.key])
    readonly property var here: picked.filter(i => i.exists !== false)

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
            wb.act(card, verb + ":" + list.map(i => i.key).join("\n"))
        if (verb === "remove")
            selected = ({})
    }
    function uriList(list) {
        return list.filter(i => i.exists !== false).map(i => i.url).join("\r\n")
    }
    Timer { id: clearTimer; interval: 3000; onTriggered: root.confirmClear = false } // only after a tap on 清空

    Row { // on the switch's line, at the right, as 岛仔's 清空 / 添加: how many, then what to do
        id: tools
        objectName: "wbShelfTools"
        anchors.right: parent.right
        height: root.wb.switchH
        spacing: 6
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.items.length > 0
            text: root.picked.length ? "已选 " + root.picked.length + " / " + root.items.length : Wb.big(root.items.length) + " 个文件"
            color: root.picked.length ? root.wb.accent : root.wb.muted
            font.pixelSize: 11
            font.features: { "tnum": 1 }
        }
        WbPill { // nothing picked: 清空, then 保持展开
            objectName: "wbShelfClear"
            height: parent.height
            visible: root.picked.length === 0 && root.items.length > 0
            iconName: "trash-2"
            text: root.confirmClear ? "确认清空" : "清空"
            warn: root.confirmClear
            tip: root.confirmClear ? "再点一次清空置物架, 文件本身不动" : "清空置物架"
            onClicked: {
                if (root.confirmClear) {
                    clearTimer.stop()
                    root.confirmClear = false
                    root.wb.act(root.card, "clear")
                } else {
                    root.confirmClear = true
                    clearTimer.restart()
                }
            }
        }
        WbPill {
            objectName: "keepOpen"
            height: parent.height
            visible: root.picked.length === 0
            iconName: "pin"
            text: "保持展开"
            on: root.wb.keepOpen
            accent: root.wb.accent
            tip: on ? "移开时收起" : "移开时也不收起"
            onClicked: root.wb.keepOpenToggled()
        }
        WbPill { // files picked: what to do with them
            height: parent.height
            visible: root.picked.length > 0
            primary: true
            accent: root.wb.accent
            text: "打开"
            enabled: root.here.length > 0
            onClicked: root.run("open", root.here)
        }
        WbPill {
            height: parent.height
            visible: root.picked.length > 0
            text: "定位"
            enabled: root.here.length > 0
            tip: "在文件管理器里显示"
            onClicked: root.run("reveal", root.here)
        }
        WbPill {
            height: parent.height
            visible: root.picked.length > 0
            text: "移除"
            tip: "从置物架移除, 文件不动"
            onClicked: root.run("remove", root.picked)
        }
    }

    Item { // the tiles across the whole width, straight on the island's black as 岛仔 sets them
        id: cardBox
        y: root.wb.switchH + 4
        width: root.width
        height: root.height - y
        clip: true
        layer.enabled: true // as WbCard: tiles past the edge must not draw
        Text {
            objectName: "wbEmpty"
            visible: root.items.length === 0
            anchors.centerIn: parent
            width: parent.width - 24
            horizontalAlignment: Text.AlignHCenter
            text: "把文件拖到岛上, 先放这里\n只记位置, 不复制文件"
            color: "#8e8e93"
            font.pixelSize: 12
            lineHeight: 1.2
            elide: Text.ElideRight
        }
        ListView {
            id: strip
            objectName: "wbShelfStrip"
            // 岛仔: five tiles across (fewer when the island is narrower than 5 x 76)
            readonly property real tileW: Math.max(64, Math.floor(width / Math.max(1, Math.min(5, Math.floor(width / 76)))))
            // fewer than fit: centred under the frame's clock, as 岛仔 sets them
            x: Math.max(0, Math.floor((parent.width - root.items.length * tileW) / 2))
            width: parent.width - x
            height: parent.height
            orientation: ListView.Horizontal
            clip: true
            interactive: contentWidth > width
            boundsBehavior: Flickable.StopAtBounds
            model: root.items
            Behavior on contentX { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durBase; easing.type: Easing.OutCubic } }
            delegate: Item {
                id: tile
                objectName: "shelfRow"
                required property var modelData
                readonly property bool on: !!root.selected[modelData.key]
                readonly property bool missing: modelData.exists === false
                width: strip.tileW
                height: strip.height
                Rectangle { // the tile: lit while picked or hovered
                    anchors.fill: parent
                    anchors.margins: 2
                    radius: 10
                    color: tile.on ? Qt.rgba(1, 1, 1, 0.12) : hover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                    border.width: tile.on ? 1 : 0
                    border.color: root.wb.accent
                }
                Item { // picture: thumbnail / mime icon, or a glyph with the extension badge
                    id: art
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 4
                    width: 40; height: 40
                    opacity: tile.missing ? 0.35 : 1
                    Rectangle { anchors.fill: parent; visible: !pic.picture; radius: 9; color: "#2c2c2e" }
                    CardIcon {
                        id: pic
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: picture || ext.text === "" ? 0 : -5
                        icon: tile.modelData.art || tile.modelData.icon || "file"
                        size: picture ? 40 : 20
                        radius: 8
                    }
                    Rectangle {
                        visible: !pic.picture && ext.text !== ""
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 3
                        width: Math.min(parent.width - 6, ext.implicitWidth + 8)
                        height: 13
                        radius: 4
                        color: Wb.badgeColor(ext.text)
                        Text {
                            id: ext
                            anchors.centerIn: parent
                            width: parent.width - 4
                            horizontalAlignment: Text.AlignHCenter
                            text: tile.modelData.ext || ""
                            color: "#ffffff"
                            font.pixelSize: 8
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }
                    }
                }
                Text {
                    id: name
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: art.y + art.height + 4
                    width: parent.width - 8
                    horizontalAlignment: Text.AlignHCenter
                    text: tile.modelData.name || ""
                    color: tile.missing ? "#8e8e93" : "#ffffff"
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    font.strikeout: tile.missing
                    elide: Text.ElideMiddle // keeps the extension: design-pr…v3.pdf
                    maximumLineCount: 1
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: name.bottom
                    width: parent.width - 8
                    horizontalAlignment: Text.AlignHCenter
                    text: Wb.sizeText(tile.modelData)
                    color: tile.missing ? Theme.warning : "#8e8e93"
                    font.pixelSize: 11
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                Rectangle { // remove from the shelf (the file stays): 岛仔's x on the picture's corner
                    x: art.x + art.width - width / 2 - 1
                    y: art.y - 4
                    width: 18; height: 18; radius: 9
                    color: removeBtn.hovered ? "#7a2a33" : "#3a3a3c"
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
        WheelHandler { // more tiles than fit: the wheel walks them a tile at a time, else it switches pages as elsewhere
            enabled: strip.interactive
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            property real acc: 0
            onWheel: event => {
                acc += Math.abs(event.angleDelta.x) > Math.abs(event.angleDelta.y) ? event.angleDelta.x : event.angleDelta.y
                if (Math.abs(acc) >= 120) {
                    const max = Math.max(0, strip.contentWidth - strip.width)
                    strip.contentX = Math.max(0, Math.min(max, strip.contentX + (acc < 0 ? 1 : -1) * strip.tileW))
                    acc = 0
                }
            }
        }
        Rectangle { // where the strip is: a 2 px bar along the bottom while tiles run past the card
            visible: strip.interactive
            x: strip.x + strip.visibleArea.xPosition * strip.width
            y: parent.height - 2
            width: Math.max(12, strip.visibleArea.widthRatio * strip.width)
            height: 2
            radius: 1
            color: Qt.rgba(1, 1, 1, 0.28)
        }
    }
}
