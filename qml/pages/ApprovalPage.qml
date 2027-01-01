// ApprovalPage: something waits for a yes or no (ArchGuard polkit, home-write guard). Shield, 需要授权, the action
// and the program asking, then 拒绝 as a label and 允许 as the white pill. High risk (urgency 3) turns the shield
// and the heading red; the island behind it tints red too (IslandSurface). Nothing here approves by itself.
// A card with input (a polkit password) adds a field; its primary action submits the text through answer.
// A card with requester says who asked: icon and name (未验证 when the name could be made up), process and pid, the
// package / unit id, and the process chain, which opens on a tap. Its strings are shown as plain text only.
//   ApprovalPage { card: activity; onAct: id => hub.activate(card.id, id); onAnswer: t => hub.answer(card.id, t) }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    objectName: "approvalPage" // ShotStage opens the chain by this name
    property var card
    property bool busy: false
    readonly property bool high: Island.highRisk(card)
    readonly property color tint: high ? "#ff5a5a" : Theme.warning
    readonly property var input: root.card.input && root.card.input.prompt !== undefined ? root.card.input : null
    readonly property bool waiting: root.busy || (!!root.input && root.input.busy === true)
    readonly property var who: root.card.requester || ({})
    readonly property string whoName: root.who.name || root.who.process || ""
    readonly property string whoSub: [root.who.name ? [root.who.process || "", root.who.pid ? String(root.who.pid) : ""]
                                          .filter(s => s !== "").join(" ") : (root.who.pid ? String(root.who.pid) : ""),
                                      root.who.id || ""].filter(s => s !== "").join(" · ")
    property bool chainOpen: false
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
            Layout.minimumWidth: implicitWidth
            text: root.high ? "需要授权 · 高风险" : "需要授权"
            color: root.high ? "#ff8a8a" : "#ffffff"
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
        }
        Item { Layout.fillWidth: true }
        Text {
            visible: root.whoName === "" // the requester row below says it better
            text: root.card.subtitle || ""
            textFormat: Text.PlainText
            color: Qt.rgba(1, 1, 1, 0.45)
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideLeft
            Layout.maximumWidth: 170
            Layout.minimumWidth: 0
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: root.whoName !== ""
        spacing: 10
        CardIcon {
            icon: (root.who.icon || "") + "|" + (root.who.kind === "terminal" ? "terminal" : "user")
            size: 28
            radius: 7
            Layout.alignment: Qt.AlignTop
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 1
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Text {
                    text: root.whoName
                    textFormat: Text.PlainText
                    color: "#ffffff"
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                }
                Rectangle {
                    visible: root.who.unverified === true
                    radius: height / 2
                    color: Qt.rgba(1, 0.71, 0.25, 0.16)
                    border.color: Qt.rgba(1, 0.71, 0.25, 0.4)
                    implicitHeight: 18
                    implicitWidth: unverified.implicitWidth + 12
                    Text {
                        id: unverified
                        anchors.centerIn: parent
                        text: "未验证"
                        color: "#ffb840"
                        font.pixelSize: Theme.fontCaption
                    }
                }
            }
            Text {
                visible: text !== ""
                text: root.whoSub
                textFormat: Text.PlainText
                color: Qt.rgba(1, 1, 1, 0.45)
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideMiddle
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }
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
    RowLayout {
        Layout.fillWidth: true
        visible: (root.who.chain || "") !== ""
        spacing: 4
        Icon { name: root.chainOpen ? "chevron-down" : "chevron-right"; size: 12; color: Qt.rgba(1, 1, 1, 0.45) }
        Text {
            text: root.who.chain || ""
            textFormat: Text.PlainText
            color: Qt.rgba(1, 1, 1, 0.55)
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideMiddle
            Layout.fillWidth: true
            Layout.minimumWidth: 0
        }
        TapHandler { onTapped: root.chainOpen = !root.chainOpen }
    }
    Repeater {
        model: root.chainOpen ? (root.who.nodes || []) : []
        delegate: Text {
            required property var modelData
            required property int index
            Layout.fillWidth: true
            Layout.leftMargin: 16 + Math.min(index, 6) * 6
            text: modelData.label + (modelData.pid ? " " + modelData.pid : "") + (modelData.cmd ? "  " + modelData.cmd : "")
                  + (modelData.cwd ? "  @ " + modelData.cwd : "")
            textFormat: Text.PlainText
            color: Qt.rgba(1, 1, 1, 0.5)
            font.family: Theme.fontMono
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideMiddle
        }
    }
    Text {
        Layout.fillWidth: true
        visible: !!root.input && (root.input.identity || "") !== ""
        text: "身份 " + (root.input ? root.input.identity : "")
        textFormat: Text.PlainText
        color: Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideMiddle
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
        textFormat: Text.PlainText
        color: "#ff8a8a"
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
    ActionBar {
        Layout.fillWidth: true
        Layout.topMargin: 2
        actions: root.card.actions || []
        enabled_: !root.waiting
        onTriggered: id => id === "allow" && root.input ? root.submit() : root.act(id)
    }
}
