// PillContent: the collapsed island = Hub.top in one line: icon, title, and on the right the live part
// (recording waveform, playing bars of the song, or the card's value such as ↑↓ speed), plus how many cards wait.
//   PillContent { hub: Hub; card: Hub.top }
import QtQuick
import QtQuick.Layouts
import HxUi

Item {
    id: root
    property QtObject hub
    property var card: null
    readonly property bool has: !!card && !!card.id
    readonly property bool voice: has && (card.kind === "voice" || card.provider === "voice")
    readonly property bool media: has && card.kind === "media"
    implicitWidth: row.implicitWidth
    implicitHeight: 38

    RowLayout {
        id: row
        anchors.fill: parent
        spacing: Theme.space2
        visible: root.has

        CardIcon {
            icon: root.has ? root.card.icon : ""
            title: root.has ? root.card.title : ""
            size: 22
            tint: root.has && root.card.urgency === 2 ? Theme.warning : Theme.brand
        }
        Text {
            Layout.fillWidth: true
            Layout.maximumWidth: 200
            text: !root.has ? "" : root.media && root.card.subtitle ? root.card.title + "  ·  " + root.card.subtitle.split(" · ")[0]
                                                                    : root.card.title
            color: Theme.foreground
            font.pixelSize: Theme.fontBody
            font.weight: Font.Medium
            elide: Text.ElideRight
        }
        Waveform {
            visible: root.voice
            level: root.hub && root.hub.topLevel !== undefined ? root.hub.topLevel : root.card.level // top's level, live
            active: root.voice && root.card.active
            bars: 7
            maxHeight: 16
        }
        Text {
            visible: !root.voice && root.has && !!root.card.value
            text: root.has && root.card.value ? root.card.value : ""
            color: Theme.mutedForeground
            font.pixelSize: Theme.fontSmall
            font.features: { "tnum": 1 }
        }
        Icon {
            visible: root.media
            name: root.media && root.card.active ? "pause" : "play"
            size: 14
            color: Theme.mutedForeground
        }
        Badge {
            visible: root.hub && root.hub.count > 1
            text: root.hub ? String(root.hub.count) : ""
            tone: "brand"
        }
    }
}
