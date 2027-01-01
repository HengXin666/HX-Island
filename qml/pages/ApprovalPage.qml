// ApprovalPage: something waits for a yes or no (ArchGuard polkit, home-write guard), a transient activity: it pops
// over the island, gets no page dot, and the island goes back to its page once it is answered. Laid out as 岛仔's
// notice strip (TransientBar): the shield at the left, what is asked bold on one line over who asks in grey
// (高风险 · name · process pid, 未验证), 拒绝 and 允许 as capsules at the right (允许 in the accent). Under the strip
// one grey mono line says the exact command; a requester's process chain sits on it and opens on a tap (the chain's
// rows scroll inside, the island does not grow). High risk (urgency 3) turns the shield and 需要授权 red; the island
// behind it tints red too (IslandSurface). Nothing here approves by itself.
// A card with input (a polkit password) puts a field beside the command; its primary action submits the text
// through answer. Every string from the requester is plain text.
//   ApprovalPage { card: activity; onAct: id => hub.activate(card.id, id); onAnswer: t => hub.answer(card.id, t) }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

Item {
    id: root
    objectName: "approvalPage" // ShotStage opens the chain by this name
    property var card
    property bool busy: false
    readonly property bool isTransient: true // "transient" is a reserved word in QML: the frame reads isTransient
    readonly property var titleParts: ["需要", "授权"]
    readonly property bool high: Island.highRisk(card)
    readonly property color accent: high ? "#ff5a5a" : "#ffc43d" // = island.js transientTitle
    readonly property var input: card && card.input && card.input.prompt !== undefined ? card.input : null
    readonly property bool waiting: busy || (!!input && input.busy === true)
    readonly property var who: card && card.requester || ({})
    readonly property string whoName: who.name || who.process || ""
    readonly property string whoProc: who.name ? [who.process || "", who.pid ? String(who.pid) : ""].filter(s => s !== "").join(" ")
                                               : (who.pid ? String(who.pid) : "")
    // the frame's title already says 需要授权: the caption is who asks (高风险 first when it is)
    readonly property string caption: [high ? "高风险" : "", whoName !== "" ? whoName : (card && card.subtitle || ""),
                                       whoProc].filter(s => s !== "").join(" · ")
    readonly property string detailText: card ? card.value || "" : ""
    readonly property bool hasChain: (who.chain || "") !== ""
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
    readonly property bool hasDetail: detailText !== "" || hasChain || !!input
    readonly property int detailH: !hasDetail ? 0 : input ? 32 : chainOpen ? 46 : 20
    // at most the frame's 440 x 110 content area: the strip, then one row (the command, the chain, the password)
    implicitWidth: 440
    implicitHeight: 55 + (hasDetail ? detailH + 8 : 0)

    TransientBar {
        id: bar
        anchors.left: parent.left
        anchors.right: parent.right
        y: Math.max(0, (root.height - root.implicitHeight) / 2)
        height: 55
        icon: root.high ? "triangle-alert" : (root.card && root.card.icon ? root.card.icon + "|shield" : "shield")
        accent: root.accent
        title: root.card ? root.card.title || "" : ""
        caption: root.caption
        captionColor: root.high ? "#ff8a8a" : "#8e8e93"
        actions: root.card ? root.card.actions || [] : []
        enabled_: !root.waiting
        onTriggered: id => id === "allow" && root.input ? root.submit() : root.act(id)

        Rectangle { // the name could be made up (an AppImage naming itself)
            visible: root.who.unverified === true
            anchors.verticalCenter: parent.verticalCenter
            radius: height / 2
            color: Qt.rgba(1, 0.71, 0.25, 0.16)
            implicitHeight: 20
            implicitWidth: unverified.implicitWidth + 14
            Text {
                id: unverified
                anchors.centerIn: parent
                text: "未验证"
                color: "#ffb840"
                font.pixelSize: Theme.fontCaption
                font.weight: Font.DemiBold
            }
        }
    }

    RowLayout { // the exact command, or the chain, or the password: one row under the strip
        visible: root.hasDetail
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: bar.bottom
        anchors.leftMargin: 18 + 24 + 12 // under the title, past the glyph
        anchors.rightMargin: 16
        height: root.detailH
        spacing: 10

        Item { // the command, with the chain on it when there is one
            Layout.fillWidth: true
            Layout.minimumWidth: 60
            Layout.fillHeight: true
            visible: !root.chainOpen || !!root.input
            RowLayout {
                anchors.fill: parent
                spacing: 4
                Icon {
                    visible: root.hasChain
                    name: "chevron-right"; size: 12; color: Qt.rgba(1, 1, 1, 0.45)
                }
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.hasChain && root.detailText === "" ? root.who.chain : root.detailText
                    textFormat: Text.PlainText
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideMiddle
                    maximumLineCount: 1
                }
            }
            TapHandler { enabled: root.hasChain; onTapped: root.chainOpen = true }
        }
        ListView { // the chain, opened: one process a row, scrolling inside
            visible: root.chainOpen && !root.input
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.chainOpen ? [{ label: root.who.chain || "", head: true }].concat(root.who.nodes || []) : []
            delegate: Text {
                required property var modelData
                required property int index
                width: ListView.view.width
                height: 15
                leftPadding: modelData.head ? 0 : 12 + Math.min(index - 1, 6) * 6
                text: modelData.head ? modelData.label
                                     : modelData.label + (modelData.pid ? " " + modelData.pid : "") + (modelData.cmd ? "  " + modelData.cmd : "")
                                       + (modelData.cwd ? "  @ " + modelData.cwd : "")
                textFormat: Text.PlainText
                color: Qt.rgba(1, 1, 1, modelData.head ? 0.7 : 0.5)
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideMiddle
            }
            TapHandler { onTapped: root.chainOpen = false }
        }
        TextField {
            id: field
            visible: !!root.input
            Layout.preferredWidth: Math.min(220, parent.width * 0.55)
            Layout.preferredHeight: 30
            iconName: "lock"
            enabled: !root.waiting
            echoMode: root.input && root.input.secret === false ? TextInput.Normal : TextInput.Password
            placeholderText: {
                const p = ((root.input && root.input.prompt) || "密码").replace(/[:：]\s*$/, "")
                const id = root.input && root.input.identity ? root.input.identity : ""
                return root.input && root.input.error ? root.input.error : id !== "" ? p + " (" + id + ")" : p
            }
            error: !!root.input && (root.input.error || "") !== ""
            Accessible.name: placeholderText
            onAccepted: root.submit()
        }
    }
}
