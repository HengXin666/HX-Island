// ApprovalPage: something waits for a yes or no (ArchGuard polkit, home-write guard). Shield, 需要授权, the action
// and the program asking, then 拒绝 as a label and 允许 as the white pill. High risk (urgency 3) turns the shield
// and the heading red; the island behind it tints red too (IslandSurface). Nothing here approves by itself.
// A card with input (a polkit password) adds a field; its primary action submits the text through answer.
//   ApprovalPage { card: activity; onAct: id => hub.activate(card.id, id); onAnswer: t => hub.answer(card.id, t) }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property bool busy: false
    readonly property bool high: Island.highRisk(card)
    readonly property color tint: high ? "#ff5a5a" : Theme.warning
    readonly property var input: root.card.input && root.card.input.prompt !== undefined ? root.card.input : null
    readonly property bool waiting: root.busy || (!!root.input && root.input.busy === true)
    signal act(string actionId)
    signal answer(string text)

    function submit() {
        if (field.text.length === 0) {
            field.forceActiveFocus()
            return
        }
        root.answer(field.text)
        field.text = ""
    }
    onInputChanged: if (input && !waiting) field.forceActiveFocus()
    spacing: Theme.space3

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Icon { name: root.high ? "triangle-alert" : "shield"; size: 20; color: root.tint; strokeWidth: 2.2 }
        Text {
            text: root.high ? "需要授权 · 高风险" : "需要授权"
            color: root.high ? "#ff8a8a" : "#ffffff"
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }
        Item { Layout.fillWidth: true }
        Text {
            text: root.card.subtitle || ""
            color: Qt.rgba(1, 1, 1, 0.45)
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideLeft
            Layout.maximumWidth: 170
        }
    }
    Text {
        Layout.fillWidth: true
        text: root.card.title || ""
        color: "#ffffff"
        font.pixelSize: Theme.fontLarge
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.value || ""
        color: Qt.rgba(1, 1, 1, 0.6)
        font.family: Theme.fontMono
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WrapAnywhere
        maximumLineCount: 3
        elide: Text.ElideRight
        lineHeight: 1.15
    }
    Text {
        Layout.fillWidth: true
        visible: !!root.input && (root.input.identity || "") !== ""
        text: "身份 " + (root.input ? root.input.identity : "")
        color: Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontCaption
    }
    TextField {
        id: field
        Layout.fillWidth: true
        visible: !!root.input
        iconName: "lock"
        enabled: !root.waiting
        echoMode: root.input && root.input.secret === false ? TextInput.Normal : TextInput.Password
        placeholderText: ((root.input && root.input.prompt) || "密码").replace(/[:：]\s*$/, "")
        error: !!root.input && (root.input.error || "") !== ""
        Accessible.name: placeholderText
        onAccepted: root.submit()
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.input ? (root.input.error || "") : ""
        color: "#ff8a8a"
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
    }
    ActionBar {
        Layout.fillWidth: true
        Layout.topMargin: 2
        actions: root.card.actions || []
        enabled_: !root.waiting
        onTriggered: id => id === "allow" && root.input ? root.submit() : root.act(id)
    }
}
