// ClipPage: Klipper's newest texts, pinned ones first. A tap copies the text again (Klipper setClipboardContents) and
// says so on the row for a moment; the pin keeps a text on the island even after Klipper forgets it.
//   ClipPage { card: clipCard; hub: Hub; keepOpen: view.keepOpen; onKeepOpenToggled: ... }
// card.items: [{ key, text (one-line preview), chars, pinned }] (src/providers/clip_provider.h)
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
    readonly property var items: card.items || []
    readonly property int rowH: 40
    signal keepOpenToggled()
    spacing: Theme.space2

    Timer { id: copiedTimer; interval: 1400; onTriggered: root.copiedKey = "" } // only after a tap
    function copy(key) {
        hub.activate(card.id, "copy:" + key)
        copiedKey = key
        copiedTimer.restart()
    }

    PageHeader {
        Layout.fillWidth: true
        icon: "clipboard"
        title: root.card.title || "剪贴板"
        subtitle: root.card.subtitle || ""
        KeepOpenButton { on: root.keepOpen; onToggled: root.keepOpenToggled() }
    }
    Text {
        visible: root.items.length === 0
        Layout.fillWidth: true
        Layout.topMargin: Theme.space3
        Layout.bottomMargin: Theme.space3
        horizontalAlignment: Text.AlignHCenter
        text: "还没有复制过文字"
        color: Qt.rgba(1, 1, 1, 0.5)
        font.pixelSize: Theme.fontSmall
    }
    ListView {
        id: list
        visible: count > 0
        Layout.fillWidth: true
        implicitHeight: Math.min(count, 6) * root.rowH
        clip: true
        interactive: count > 6
        boundsBehavior: Flickable.StopAtBounds
        model: root.items
        B.ScrollBar.vertical: ScrollBar { visible: list.count > 6 }
        delegate: Item {
            id: row
            objectName: "clipRow"
            required property var modelData
            readonly property bool copied: root.copiedKey === modelData.key
            width: list.width
            height: root.rowH
            Rectangle {
                anchors.fill: parent
                anchors.topMargin: 2
                anchors.bottomMargin: 2
                radius: 10
                color: hover.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 2
                spacing: Theme.space2
                Text {
                    Layout.fillWidth: true
                    text: row.modelData.text || ""
                    color: "#ffffff"
                    font.pixelSize: Theme.fontBody
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                Text {
                    visible: row.copied
                    text: "已复制"
                    color: Theme.brand
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                }
                Icon { visible: !row.copied && hover.hovered; name: "copy"; size: 14; color: Qt.rgba(1, 1, 1, 0.5) }
                GlyphButton {
                    visible: row.modelData.pinned || hover.hovered
                    iconName: "pin"; size: 14
                    color: row.modelData.pinned ? Theme.brand : Qt.rgba(1, 1, 1, 0.5)
                    tip: row.modelData.pinned ? "取消固定" : "固定在岛上"
                    onClicked: root.hub.activate(root.card.id, (row.modelData.pinned ? "unpin:" : "pin:") + row.modelData.key)
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.copy(row.modelData.key) }
        }
    }
}
