// WbClip: the workbench's 剪贴板 section, as 岛仔's clip list: how many texts on the left with 搜索 and 保持展开; on the
// right Klipper's newest texts, pinned ones first: a dot (or the pin), the text on one line, when it was copied. A tap
// copies the text again (clip provider "copy:<key>", Klipper setClipboardContents) and the row says 已复制 for a
// moment; the pin keeps a text on the island after Klipper forgets it; the whole text (up to its first lines) is
// the row's tooltip. 搜索 turns the card's first line into a filter field.
//   WbClip { wb: page; card: clipCard }   card.items: src/providers/clip_provider.h
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

import "workbench.js" as Wb

Item {
    id: root
    objectName: "clipPage"
    required property Item wb
    property var card: null
    property string copiedKey: ""
    property bool searching: false
    property string query: ""
    readonly property var items: card ? card.items || [] : []
    readonly property var shown: {
        const q = query.trim().toLowerCase()
        return q === "" ? items : items.filter(i => String(i.full || i.text || "").toLowerCase().indexOf(q) >= 0)
    }

    Timer { id: copiedTimer; interval: 1400; onTriggered: root.copiedKey = "" } // only after a tap
    function copy(key) {
        wb.act(card, "copy:" + key)
        copiedKey = key
        copiedTimer.restart()
    }
    onSearchingChanged: {
        if (searching)
            Qt.callLater(() => field.forceActiveFocus())
        else
            field.text = ""
    }

    Item { // the left column under the switch
        x: 0
        y: root.wb.switchH + 2
        width: root.wb.leftW
        height: root.height - y
        WbHero {
            width: parent.width
            value: root.query.trim() !== "" ? String(root.shown.length) : Wb.big(root.items.length)
            caption: root.copiedKey !== "" ? "已复制" : root.query.trim() !== "" ? "条找到 / " + root.items.length : "条记录"
            hot: root.copiedKey !== ""
            accent: root.wb.accent
            detail: root.items.length ? "点一下重新复制" : "还没有复制过文字"
        }
        Row {
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: 6
            WbPill {
                objectName: "wbClipSearch"
                visible: root.items.length > 3 || root.searching
                iconName: root.searching ? "x" : "search"
                text: root.searching ? "收起" : "搜索"
                on: root.searching
                accent: root.wb.accent
                onClicked: root.searching = !root.searching
            }
            WbPill {
                objectName: "keepOpen"
                iconName: "pin"
                text: "保持展开"
                on: root.wb.keepOpen
                accent: root.wb.accent
                tip: on ? "移开时收起" : "移开时也不收起"
                onClicked: root.wb.keepOpenToggled()
            }
        }
    }

    WbCard {
        id: box
        x: root.wb.leftW + root.wb.gap
        width: root.width - x
        height: root.height
        model: root.shown
        empty: root.items.length ? "没有找到 “" + root.query.trim() + "”" : "还没有复制过文字"
        // the search field takes the card's first line
        list.y: root.searching ? 6 + 30 : 6
        list.height: box.height - box.list.y - 6
        delegate: Item {
            id: row
            objectName: "clipRow"
            required property var modelData
            readonly property bool copied: root.copiedKey === modelData.key
            width: ListView.view.width - (ListView.view.more ? 6 : 0)
            height: 30
            Rectangle {
                anchors.fill: parent
                radius: 8
                color: tap.pressed ? Qt.rgba(1, 1, 1, 0.14) : row.copied ? Qt.rgba(1, 1, 1, 0.1) : hover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
            }
            Item {
                id: mark
                x: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 12; height: 12
                Icon { visible: !!row.modelData.pinned; anchors.centerIn: parent; name: "pin"; size: 12; color: Theme.info }
                Rectangle {
                    visible: !row.modelData.pinned
                    anchors.centerIn: parent
                    width: 5; height: 5; radius: 2.5
                    color: "#8e8e93"
                }
            }
            Text {
                x: mark.x + mark.width + 8
                width: side.x - 8 - x
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData.text || ""
                color: "#ffffff"
                font.pixelSize: 14
                elide: Text.ElideRight
                maximumLineCount: 1
                textFormat: Text.PlainText
            }
            Row {
                id: side
                anchors.right: parent.right
                anchors.rightMargin: 2
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: text !== ""
                    text: row.copied ? "已复制" : Wb.clock(row.modelData.at, root.wb.clock)
                    color: row.copied ? root.wb.accent : "#8e8e93"
                    font.pixelSize: 12
                    font.weight: row.copied ? Font.DemiBold : Font.Normal
                    font.features: { "tnum": 1 }
                }
                GlyphButton {
                    objectName: "clipPin"
                    anchors.verticalCenter: parent.verticalCenter
                    opacity: row.modelData.pinned || hover.hovered ? 1 : 0
                    iconName: "pin"
                    size: 13
                    color: row.modelData.pinned ? Theme.info : Qt.rgba(1, 1, 1, 0.6)
                    tip: row.modelData.pinned ? "取消固定" : "固定在岛上"
                    onClicked: root.wb.act(root.card, (row.modelData.pinned ? "unpin:" : "pin:") + row.modelData.key)
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: tap; onTapped: root.copy(row.modelData.key) }
            B.ToolTip.visible: hover.hovered && ((row.modelData.lines || 1) > 1 || (row.modelData.chars || 0) > 24)
            B.ToolTip.delay: 800
            B.ToolTip.text: row.modelData.full || row.modelData.text || ""
        }

        Rectangle { // 搜索: the field on the card's first line (the island takes keys once clicked)
            visible: root.searching
            x: 6; y: 6
            width: parent.width - 12
            height: 26
            radius: 13
            color: "#2c2c2e"
            Icon {
                id: lens
                x: 9
                anchors.verticalCenter: parent.verticalCenter
                name: "search"; size: 12; color: "#8e8e93"
            }
            TextInput {
                id: field
                objectName: "clipSearch"
                anchors.left: lens.right
                anchors.leftMargin: 6
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                color: "#ffffff"
                selectionColor: root.wb.accent
                font.pixelSize: 13
                clip: true
                onTextChanged: root.query = text
                Keys.onEscapePressed: root.searching = false
                Text {
                    visible: field.text === ""
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    text: "搜索剪贴板"
                    color: "#8e8e93"
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
            }
        }
    }
}
