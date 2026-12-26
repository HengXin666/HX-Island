// ActionRow: a card's actions as buttons. style primary -> primary, danger -> danger, plain -> secondary.
//   ActionRow { actions: card.actions; skip: ["prev"]; onTriggered: id => hub.activate(card.id, id) }
import QtQuick
import QtQuick.Layouts
import HxUi

RowLayout {
    id: root
    property var actions: []
    property var skip: []
    property string size: "sm"
    property bool fill: false // stretch the buttons to share the row
    signal triggered(string actionId)
    spacing: Theme.space2
    visible: list.length > 0
    readonly property var list: (actions || []).filter(a => root.skip.indexOf(a.id) < 0)

    Repeater {
        model: root.list
        Button {
            required property var modelData
            Layout.fillWidth: root.fill
            size: root.size
            kind: modelData.style === "primary" ? "primary" : modelData.style === "danger" ? "danger" : "secondary"
            iconName: modelData.icon || ""
            text: modelData.label || modelData.id
            onClicked: root.triggered(modelData.id)
        }
    }
    Item { Layout.fillWidth: !root.fill; visible: !root.fill }
}
