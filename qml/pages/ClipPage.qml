// ClipPage: Klipper's newest texts, pinned ones first, as a list on a card: a dot (or the pin), the text on one line,
// when it was copied. A tap copies the text again (Klipper setClipboardContents) and says so on the row for a moment;
// the pin keeps a text on the island even after Klipper forgets it; the chevron opens the row to show the text as
// written (line breaks kept, up to 6 lines) with its length. Over 6 texts a search field filters them.
//   ClipPage { card: clipCard; hub: Hub; keepOpen: view.keepOpen; onKeepOpenToggled: ... }
// card.items: [{ key, text (one-line preview), full (the start as written), chars, lines, pinned, at (ms, 0 unknown) }]
// (src/providers/clip_provider.h)
import QtQuick
import QtQuick.Controls.Basic as B
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    objectName: "clipPage"
    property var card
    property QtObject hub
    property bool keepOpen: false
    property bool embedded: false // inside ShelfPage's 剪贴板 tab: the top bar carries the pill and the pin
    property string copiedKey: ""
    property string openKey: ""
    property string query: ""
    readonly property var items: card.items || []
    readonly property bool searchable: false // 岛仔's clipboard has no search field: 4 rows and the wheel
    readonly property var shown: {
        const q = query.trim().toLowerCase()
        return q === "" ? items : items.filter(i => String(i.full || i.text || "").toLowerCase().indexOf(q) >= 0)
    }
    readonly property real rowH: 22.5                  // daozai src/pages.rs:1186 y = 44 + row * 22.5
    readonly property int maxRows: 4                   // daozai src/pages.rs:16 CLIP_ROWS
    readonly property color cardColor: "#161618"       // daozai src/theme.rs:31 CARD
    readonly property color blue: "#3eacf8"            // daozai src/theme.rs:15 BLUE
    readonly property color gray: "#b2b2ba"            // daozai src/theme.rs:27 GRAY
    readonly property color dim: "#8e8e99"             // daozai src/theme.rs:28 DIM
    readonly property real body: 11.5                  // daozai src/theme.rs:67 size::BODY
    readonly property real tiny: 10                    // daozai src/theme.rs:69 size::TINY
    property real openExtra: 0 // the open row's preview: the card grows by it rather than cutting it
    signal keepOpenToggled()
    signal tabRequested(int tab) // 0 置物架, 1 剪贴板 (岛仔 shelf_tabs)
    spacing: 4

    Timer { id: copiedTimer; interval: 1400; onTriggered: root.copiedKey = "" } // only after a tap
    function copy(key) {
        hub.activate(card.id, "copy:" + key)
        copiedKey = key
        copiedTimer.restart()
    }
    function clock(ms) {
        if (!ms)
            return ""
        const t = new Date(ms), now = new Date()
        const day = d => new Date(d.getFullYear(), d.getMonth(), d.getDate()).getTime()
        const days = Math.round((day(now) - day(t)) / 86400000)
        if (days <= 0)
            return Qt.formatTime(t, "HH:mm")
        if (days === 1)
            return "昨天"
        return (t.getMonth() + 1) + "/" + t.getDate()
    }
    function count(n) {
        return String(n).replace(/\B(?=(\d{3})+(?!\d))/g, ",")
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

    ShelfTabs {
        visible: !root.embedded
        Layout.fillWidth: true
        current: 1
        onPicked: tab => root.tabRequested(tab)
        KeepOpenButton { on: root.keepOpen; onClicked: root.keepOpenToggled() }
    }

    Rectangle { // search: the island takes keys once clicked (layer shell, on demand)
        visible: root.searchable
        Layout.fillWidth: true
        implicitHeight: 28
        radius: height / 2
        color: field.activeFocus ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.07)
        border.width: field.activeFocus ? 1 : 0
        border.color: Qt.rgba(1, 1, 1, 0.2)
        Icon {
            id: lens
            anchors.left: parent.left
            anchors.leftMargin: Theme.space3 - 2
            anchors.verticalCenter: parent.verticalCenter
            name: "search"
            size: 13
            color: Qt.rgba(1, 1, 1, 0.5)
        }
        TextInput {
            id: field
            objectName: "clipSearch"
            anchors.left: lens.right
            anchors.leftMargin: Theme.space2
            anchors.right: clearQuery.left
            anchors.rightMargin: Theme.space1
            anchors.verticalCenter: parent.verticalCenter
            color: "#ffffff"
            selectionColor: Theme.brand
            selectedTextColor: Theme.brandForeground
            font.pixelSize: Theme.fontSmall
            clip: true
            onTextChanged: root.query = text
            Keys.onEscapePressed: event => {
                event.accepted = text !== ""
                text = ""
            }
            Text {
                visible: field.text === ""
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                text: "搜索剪贴板"
                color: Qt.rgba(1, 1, 1, 0.4)
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
        }
        GlyphButton {
            id: clearQuery
            anchors.right: parent.right
            anchors.rightMargin: 2
            anchors.verticalCenter: parent.verticalCenter
            visible: field.text !== ""
            width: visible ? implicitWidth : 0
            iconName: "x"
            size: 12
            color: Qt.rgba(1, 1, 1, 0.6)
            tip: "清除"
            focusPolicy: Qt.NoFocus
            onClicked: field.text = ""
        }
    }

    Text {
        visible: root.shown.length === 0
        Layout.fillWidth: true
        Layout.topMargin: Theme.space3
        Layout.bottomMargin: Theme.space3
        horizontalAlignment: Text.AlignHCenter
        text: root.items.length ? "没有找到 “" + root.query.trim() + "”" : "复制的文字会出现在这里" // daozai src/pages.rs:1166
        color: "#ffffff"
        font.pixelSize: 12
        font.weight: Font.DemiBold
        elide: Text.ElideMiddle
        maximumLineCount: 1
    }

    Rectangle { // the list's card
        visible: root.shown.length > 0
        Layout.fillWidth: true
        implicitHeight: 93                               // daozai src/pages.rs:1173 fill(42,31,335,93,12,CARD)
        radius: 12
        color: root.cardColor

        ListView {
            id: list
            anchors.fill: parent
            anchors.leftMargin: 6                        // rows 48..371 inside the 42..377 card
            anchors.rightMargin: 6
            anchors.topMargin: 3                         // first row centre y 44 = card top 31 + 13
            anchors.bottomMargin: 0
            clip: true
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            model: root.shown
            B.ScrollBar.vertical: B.ScrollBar { // 岛仔's 2.5 px track at x 371 (pages.rs:1176-1182)
                visible: list.contentHeight > list.height
                width: 2.5
                padding: 0
                contentItem: Rectangle { implicitWidth: 2.5; radius: 1.25; color: Qt.rgba(1, 1, 1, 70 / 255) }
                background: Rectangle { implicitWidth: 2.5; radius: 1.25; color: Qt.rgba(1, 1, 1, 14 / 255) }
            }
            delegate: Item {
                id: row
                objectName: "clipRow"
                required property var modelData
                required property int index
                readonly property bool copied: root.copiedKey === modelData.key
                readonly property bool open: root.openKey === modelData.key
                readonly property bool wide: (modelData.lines || 1) > 1 || (modelData.chars || 0) > 36
                width: list.width
                readonly property real extra: open ? detail.height + Theme.space2 : 0
                height: root.rowH + extra
                onExtraChanged: if (open || root.openKey === "") root.openExtra = extra
                onOpenChanged: if (open) Qt.callLater(() => list.positionViewAtIndex(index, ListView.Contain))
                Behavior on height { NumberAnimation { duration: Theme.durFast; easing.type: Easing.OutCubic } }
                clip: true

                Rectangle {
                    anchors.fill: parent
                    anchors.rightMargin: list.contentHeight > list.height ? 8 : 0
                    anchors.topMargin: 1.25
                    anchors.bottomMargin: 1.25                // 20 high hover capsule (pages.rs:1194)
                    radius: 7
                    color: hover.hovered || row.open ? Qt.rgba(1, 1, 1, 12 / 255) : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                }
                RowLayout {
                    id: line
                    x: 5                                       // dot centre x 58 = 48 + 10
                    width: parent.width - 5 - 10
                    height: root.rowH
                    spacing: 5
                    Item {
                        implicitWidth: 10
                        implicitHeight: 10
                        Icon { visible: !!row.modelData.pinned; anchors.centerIn: parent; name: "pin"; size: 10; color: root.blue }
                        Rectangle {                              // daozai src/pages.rs:1199 circle r 2.2 gray 110
                            visible: !row.modelData.pinned
                            anchors.centerIn: parent
                            width: 4.4; height: 4.4; radius: 2.2
                            color: "#6e6e6e"
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 60
                        text: row.modelData.text || ""
                        color: "#ebebeb"                         // daozai src/pages.rs:1202 gray 235
                        font.pixelSize: root.body
                        elide: Text.ElideRight
                        maximumLineCount: 1
                        textFormat: Text.PlainText
                    }
                    Text {
                        visible: text !== ""
                        text: row.copied ? "已复制" : root.clock(row.modelData.at)
                        color: row.copied ? root.blue : root.dim
                        font.pixelSize: root.tiny
                        font.weight: row.copied ? Font.DemiBold : Font.Normal
                        font.features: { "tnum": 1 }
                    }
                    Row {
                        spacing: 0
                        GlyphButton {
                            visible: false // 岛仔 has no inline expand; the full text is the row's tooltip
                            iconName: row.open ? "chevron-up" : "chevron-down"
                            size: 13
                            color: Qt.rgba(1, 1, 1, 0.6)
                            tip: row.open ? "收起" : "展开看全文"
                            onClicked: root.openKey = row.open ? "" : row.modelData.key
                        }
                        GlyphButton {
                            iconName: "pin"                          // daozai src/pages.rs:1223 always shown, 18x18 hit
                            size: 11
                            color: row.modelData.pinned || hovered ? root.blue : root.gray
                            tip: row.modelData.pinned ? "取消固定" : "固定（清空时保留）"
                            onClicked: root.hub.activate(root.card.id, (row.modelData.pinned ? "unpin:" : "pin:") + row.modelData.key)
                        }
                    }
                }
                Column { // the text as written
                    id: detail
                    visible: row.open
                    x: Theme.space2 + 12 + Theme.space2
                    y: root.rowH - 4
                    width: line.width - 12 - Theme.space2
                    spacing: Theme.space1
                    Text {
                        width: parent.width
                        text: row.modelData.full || row.modelData.text || ""
                        color: Qt.rgba(1, 1, 1, 0.78)
                        font.pixelSize: Theme.fontSmall
                        lineHeight: 1.15
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        maximumLineCount: 6
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                    Text {
                        width: parent.width
                        text: root.count(row.modelData.chars || 0) + " 字" + ((row.modelData.lines || 1) > 1 ? " · " + root.count(row.modelData.lines) + " 行" : "")
                              + " · 点一下复制全文"
                        color: Qt.rgba(1, 1, 1, 0.4)
                        font.pixelSize: Theme.fontCaption
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                }
                HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                B.ToolTip.visible: hover.hovered
                B.ToolTip.delay: 700
                B.ToolTip.text: String(row.modelData.full || row.modelData.text || "").slice(0, 400) + "\n点击复制，也可拖到其他应用"
                TapHandler { id: tap; onTapped: root.copy(row.modelData.key) }
            }
        }
    }
}
