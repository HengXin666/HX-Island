// ActionBar: a card's actions the island way (岛仔's buttons): the primary action is a white pill at the right end,
// every other action a dark pill to its left (danger: red words), an optional quiet 打开 label at the left end. The
// bar takes the width it is given; when the pills do not all fit, the ones furthest from the primary drop out
// first, so the row never runs past the island.
//   ActionBar { Layout.fillWidth: true; actions: card.actions; skip: ["prev"]; onTriggered: id => hub.activate(card.id, id) }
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
    spacing: Theme.space2
    visible: list.length > 0 || openLabel !== ""
    Layout.fillWidth: true

    readonly property int size: Theme.fontSmall
    FontMetrics { id: fm; font.pixelSize: root.size; font.weight: Font.DemiBold }
    function pillW(a) { return Math.ceil(fm.advanceWidth(a.label || a.id)) + Math.round(size * 1.6) }
    // the room left for the dark pills once the primary ones and the open label are in
    readonly property real room: {
        let w = width - (openLabel !== "" ? Math.ceil(fm.advanceWidth(openLabel)) + size + spacing : 0)
        for (const a of primary)
            w -= pillW(a) + spacing
        return w
    }
    // index of the first plain pill that still fits, counting from the right
    readonly property int firstShown: {
        let w = room
        for (let i = plain.length - 1; i >= 0; --i) {
            w -= pillW(plain[i]) + spacing
            if (w < 0)
                return i + 1
        }
        return 0
    }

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
            required property int index
            visible: index >= root.firstShown
            text: modelData.label || modelData.id
            size: root.size
            filled: true
            color: "#2a2a2d"
            ink: modelData.style === "danger" ? "#ff6b6b" : "#ffffff"
            enabled: root.enabled_
            onClicked: root.triggered(modelData.id)
        }
    }
    Repeater {
        model: root.primary
        GlyphButton {
            required property var modelData
            text: modelData.label || modelData.id
            size: root.size
            filled: true
            enabled: root.enabled_
            onClicked: root.triggered(modelData.id)
        }
    }
}
