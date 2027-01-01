// TransientActions: a transient activity's actions as a right-aligned row of capsules (TransientPill), the primary
// last and in the accent. Given less width than all of them need, the plain ones furthest from the primary drop out
// first (after the glyphs), so the row never runs past the island; the primary always stays.
//   TransientActions { actions: card.actions; accent: Theme.info; onTriggered: id => hub.activate(card.id, id) }
import QtQuick
import HxUi

Item {
    id: root
    property var actions: []
    property color accent: Theme.brand
    property bool enabled_: true
    property int pillHeight: 25
    property int fontSize: Theme.fontSmall
    property int spacing: 8
    readonly property var plain: (actions || []).filter(a => a.style !== "primary")
    readonly property var primary: (actions || []).filter(a => a.style === "primary")
    signal triggered(string actionId)

    FontMetrics { id: fm; font.pixelSize: root.fontSize; font.weight: Font.DemiBold }
    function pillW(a, icons) {
        const icon = icons && a.icon && Icons.path(a.icon) !== "" ? Math.round(root.fontSize * 1.1) + 5 : 0
        return Math.ceil(fm.advanceWidth(a.label || a.id)) + icon + Math.round(pillHeight * 0.96)
    }
    function rowW(icons) {
        let w = 0
        for (const a of primary.concat(plain))
            w += pillW(a, icons) + spacing
        return Math.max(0, w - spacing)
    }
    readonly property real fullWidth: rowW(true)
    // short of room the glyphs go first, then the plain pills furthest from the primary
    readonly property bool icons: width <= 0 || rowW(true) <= width + 0.5
    // index of the first plain pill that still fits, counting from the primary (right) end
    readonly property int firstShown: {
        let w = width
        for (const a of primary)
            w -= pillW(a, icons) + spacing
        for (let i = plain.length - 1; i >= 0; --i) {
            w -= pillW(plain[i], icons)
            if (w < 0)
                return i + 1
            w -= spacing
        }
        return 0
    }
    implicitWidth: fullWidth
    implicitHeight: (actions || []).length ? pillHeight : 0
    visible: (actions || []).length > 0

    Row {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: root.spacing
        Repeater {
            model: root.plain
            TransientPill {
                required property var modelData
                required property int index
                visible: index >= root.firstShown
                text: modelData.label || modelData.id
                iconName: root.icons ? modelData.icon || "" : ""
                danger: modelData.style === "danger"
                pillHeight: root.pillHeight
                fontSize: root.fontSize
                enabled: root.enabled_
                onClicked: root.triggered(modelData.id)
            }
        }
        Repeater {
            model: root.primary
            TransientPill {
                required property var modelData
                text: modelData.label || modelData.id
                iconName: root.icons ? modelData.icon || "" : ""
                primary: true
                accent: root.accent
                pillHeight: root.pillHeight
                fontSize: root.fontSize
                enabled: root.enabled_
                onClicked: root.triggered(modelData.id)
            }
        }
    }
}
