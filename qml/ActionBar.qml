// ActionBar: a card's actions the island way: the primary action is a white pill at the right end, every other
// action is a plain label to its left (danger in red), nothing has a box around it.
//   ActionBar { actions: card.actions; skip: ["prev"]; onTriggered: id => hub.activate(card.id, id) }
import QtQuick
import QtQuick.Layouts
import HxUi

RowLayout {
    id: root
    property var actions: []
    property var skip: []
    property string openLabel: "" // non-empty: a leading 打开 label (openRequested)
    property bool enabled_: true
    readonly property var list: (actions || []).filter(a => root.skip.indexOf(a.id) < 0)
    readonly property var plain: list.filter(a => a.style !== "primary")
    readonly property var primary: list.filter(a => a.style === "primary")
    signal triggered(string actionId)
    signal openRequested()
    spacing: 2
    visible: list.length > 0 || openLabel !== ""

    GlyphButton {
        visible: root.openLabel !== ""
        text: root.openLabel
        size: Theme.fontSmall
        color: Qt.rgba(1, 1, 1, 0.5)
        onClicked: root.openRequested()
    }
    Item { Layout.fillWidth: true }
    Repeater {
        model: root.plain
        GlyphButton {
            required property var modelData
            text: modelData.label || modelData.id
            size: Theme.fontBody
            enabled: root.enabled_
            color: modelData.style === "danger" ? "#ff6b6b" : Qt.rgba(1, 1, 1, 0.72)
            onClicked: root.triggered(modelData.id)
        }
    }
    Repeater {
        model: root.primary
        GlyphButton {
            required property var modelData
            Layout.leftMargin: 6
            text: modelData.label || modelData.id
            size: Theme.fontBody
            filled: true
            enabled: root.enabled_
            onClicked: root.triggered(modelData.id)
        }
    }
}
