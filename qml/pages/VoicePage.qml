// VoicePage: dictation in progress, a transient activity (it pops over the island while the key is held, gets no
// page dot). 岛仔's notice strip (TransientBar): the red mic at the left (完成 in the accent), the words so far bold and white on one
// line (the newest words stay in view, the start elides), 正在听写 · who grey under them, the speaking indicator
// (VoiceLevel) and 取消 / 完成 as capsules at the right.
//   VoicePage { card: activity; hub: Hub }
import QtQuick
import HxUi

Item {
    id: root
    property var card
    property QtObject hub
    readonly property bool isTransient: true // "transient" is a reserved word in QML: the frame reads isTransient
    readonly property var titleParts: ["正在", "听写"] // = island.js transientTitle
    readonly property color accent: Theme.brand
    readonly property string words: card ? card.value || "" : ""
    implicitWidth: 414
    implicitHeight: 55

    TransientBar {
        anchors.fill: parent
        icon: "hx:mic"
        accent: root.accent
        iconTint: "#ff5a5a"
        title: root.words !== "" ? root.words : (root.card ? root.card.title || "正在听写" : "")
        titleElide: root.words !== "" ? Text.ElideLeft : Text.ElideRight
        titleColor: root.words !== "" ? "#ffffff" : Qt.rgba(1, 1, 1, 0.6)
        caption: root.card ? [root.words !== "" ? root.card.title || "" : "", root.card.subtitle || ""].filter(s => s !== "").join(" · ") : ""
        actions: root.card ? root.card.actions || [] : []
        actionsShare: 0.42
        onTriggered: id => root.hub.activate(root.card.id, id)

        VoiceLevel {
            anchors.verticalCenter: parent.verticalCenter
            level: root.card ? root.card.level || 0 : 0
            bars: 9; barWidth: 3; maxHeight: 22
            color2: Theme.brand
        }
    }
}
