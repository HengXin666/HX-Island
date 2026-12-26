// MediaCard: now playing. Art, title, artist, progress that advances by itself, and the card's actions as round
// transport buttons (an action whose id has "play" shows play or pause from `active`).
//   MediaCard { card: model; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

Card {
    id: root
    property var card
    property QtObject hub
    variant: "outline"
    padding: Theme.space4
    spacing: Theme.space3

    CardHeader {
        card: root.card
        trailing: root.card.value || ""
        onOpenApp: root.hub.openApp(root.card.id)
    }
    LiveProgress {
        Layout.fillWidth: true
        progress: root.card.progress
        position: root.card.positionMs
        duration: root.card.durationMs
        rate: root.card.rate
        updatedAt: root.card.positionAt
        playing: root.card.active
    }
    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: Theme.space4
        Repeater {
            model: root.card.actions || []
            IconButton {
                required property var modelData
                readonly property bool isPlay: modelData.id.indexOf("play") >= 0
                size: isPlay ? 36 : 32
                iconSize: isPlay ? 16 : 16
                round: true
                kind: isPlay ? "filled" : "ghost"
                iconName: isPlay ? (root.card.active ? "pause" : "play") : (modelData.icon || "circle-dot")
                tip: modelData.label || ""
                onClicked: root.hub.activate(root.card.id, modelData.id)
            }
        }
    }
}
