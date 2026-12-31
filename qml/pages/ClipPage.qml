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
    property string copiedKey: ""
    property string openKey: ""
    property string query: ""
    readonly property var items: card.items || []
    readonly property bool searchable: items.length > 6
    readonly property var shown: {
        const q = query.trim().toLowerCase()
        return q === "" ? items : items.filter(i => String(i.full || i.text || "").toLowerCase().indexOf(q) >= 0)
    }
    readonly property int rowH: 32
    readonly property int maxRows: 6
    property real openExtra: 0 // the open row's preview: the card grows by it rather than cutting it
    signal keepOpenToggled()
    spacing: Theme.space2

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

    PageHeader {
        Layout.fillWidth: true
        icon: "clipboard"
        title: root.card.title || "剪贴板"
        subtitle: root.query.trim() !== "" ? "找到 " + root.shown.length + " / " + root.items.length + " 条"
                                           : (root.items.length ? root.items.length + " 条 · " : "") + (root.card.subtitle || "")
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
        text: root.items.length ? "没有找到 “" + root.query.trim() + "”" : "还没有复制过文字"
        color: Qt.rgba(1, 1, 1, 0.5)
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideMiddle
        maximumLineCount: 1
    }

    Rectangle { // the list's card
        visible: root.shown.length > 0
        Layout.fillWidth: true
        implicitHeight: Math.min(list.contentHeight, root.maxRows * root.rowH + root.openExtra) + 2 * Theme.space1
        radius: Theme.radiusLg
        color: Qt.rgba(1, 1, 1, 0.05)

        ListView {
            id: list
            anchors.fill: parent
            anchors.margins: Theme.space1
            clip: true
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            model: root.shown
            B.ScrollBar.vertical: ScrollBar { visible: list.contentHeight > list.height }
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
                    radius: Theme.radiusSm
                    color: tap.pressed ? Qt.rgba(1, 1, 1, 0.14) : hover.hovered || row.open ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                }
                RowLayout {
                    id: line
                    x: Theme.space2
                    width: parent.width - Theme.space2 - (list.contentHeight > list.height ? 10 : 2)
                    height: root.rowH
                    spacing: Theme.space2
                    Item {
                        implicitWidth: 12
                        implicitHeight: 12
                        Icon { visible: row.modelData.pinned; anchors.centerIn: parent; name: "pin"; size: 12; color: Theme.brand }
                        Rectangle {
                            visible: !row.modelData.pinned
                            anchors.centerIn: parent
                            width: 5; height: 5; radius: 2.5
                            color: Qt.rgba(1, 1, 1, 0.35)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 60
                        text: row.modelData.text || ""
                        color: "#ffffff"
                        font.pixelSize: Theme.fontBody
                        elide: Text.ElideRight
                        maximumLineCount: 1
                        textFormat: Text.PlainText
                    }
                    Text {
                        visible: text !== ""
                        text: row.copied ? "已复制" : root.clock(row.modelData.at)
                        color: row.copied ? Theme.brand : Qt.rgba(1, 1, 1, 0.42)
                        font.pixelSize: Theme.fontCaption
                        font.weight: row.copied ? Font.DemiBold : Font.Normal
                        font.features: { "tnum": 1 }
                    }
                    Row {
                        spacing: 0
                        GlyphButton {
                            visible: row.wide && (hover.hovered || row.open)
                            iconName: row.open ? "chevron-up" : "chevron-down"
                            size: 13
                            color: Qt.rgba(1, 1, 1, 0.6)
                            tip: row.open ? "收起" : "展开看全文"
                            onClicked: root.openKey = row.open ? "" : row.modelData.key
                        }
                        GlyphButton {
                            visible: row.modelData.pinned || hover.hovered
                            iconName: "pin"
                            size: 13
                            color: row.modelData.pinned ? Theme.brand : Qt.rgba(1, 1, 1, 0.6)
                            tip: row.modelData.pinned ? "取消固定" : "固定在岛上"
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
                TapHandler { id: tap; onTapped: root.copy(row.modelData.key) }
            }
        }
    }
}
