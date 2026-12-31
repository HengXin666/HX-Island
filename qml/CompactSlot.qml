// CompactSlot: one part of the compact island for a card, as the iPhone call and music pills: `leading` is the album
// art or the island's face, `label` the activity's glyph and a few words (♪ title, 需要授权, 该喝水啦, 正在听写),
// `trailing` the live part (song bars, recording level, progress ring), `minimal` the glyph alone for the bubble.
//   CompactSlot { card: activity; role: "trailing"; level: card.level }
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    property var card: null
    property string role: "leading"
    property QtObject audio: null // AudioLevels: a playing song's bars
    property QtObject palette: null // ArtPalette: the bars take the album art's first colour
    property bool shown: true     // on screen: the bars ask for levels only then
    readonly property string kind: Island.template(card)
    readonly property color accent: Theme.brand
    readonly property color tint: kind === "approval" ? (Island.highRisk(card) ? "#ff5a5a" : Theme.warning)
                                 : kind === "voice" ? "#ff5a5a" : kind === "reminder" ? accent
                                 : kind === "osd" && card.urgency >= 2 ? Theme.warning : "#ffffff"
    readonly property var speed: card ? Island.speeds(card.value) : null
    property real maxWidth: 1e6 // label: the room the pill leaves it; the words elide past it
    // label: how wide it would like to be (the pill sizes itself from this, not from the elided width)
    readonly property real naturalWidth: loader.item ? (loader.item.natural !== undefined ? loader.item.natural : loader.item.implicitWidth) : 0
    implicitWidth: loader.item ? loader.item.implicitWidth : 0
    implicitHeight: 22

    Loader {
        id: loader
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: root.role === "trailing" ? parent.right : undefined
        anchors.horizontalCenter: root.role === "minimal" ? parent.horizontalCenter : undefined
        sourceComponent: !root.card ? null : root.role === "label" ? (Island.liveLabel(root.card) !== "" ? label : null)
                       : root.role !== "trailing" ? icon
                       : root.kind === "media" ? bars
                       : root.kind === "voice" ? level
                       : (root.kind === "progress" || root.kind === "quota") && root.card.progress >= 0 ? ring
                       : root.kind === "osd" ? (root.card.progress >= 0 ? meter : root.card.value ? value : null)
                       : root.kind === "approval" || root.kind === "reminder" || root.kind === "otp" ? null // the label says it all
                       : root.card.value ? value : null
    }
    Component {
        id: icon
        CardIcon {
            icon: root.role === "leading" ? Island.lead(root.card) : Island.glyph(root.card)
            size: picture ? 22 : 19
            radius: 6
            tint: root.tint
        }
    }
    Component {
        id: bars
        AudioBars {
            audio: root.audio
            source: root.card.id || ""
            playing: !!root.card.active
            shown: root.shown
            barWidth: 3; maxHeight: 15
            readonly property var art: root.palette ? root.palette.colors(root.card.icon || "") : []
            color: art.length ? art[0] : root.accent
        }
    }
    Component {
        id: level
        VoiceLevel {
            level: root.card.level
            bars: 9; barWidth: 2; maxHeight: 16
        }
    }
    Component {
        id: label
        Row {
            spacing: 5
            readonly property real natural: 14 + spacing + words.implicitWidth
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: Island.liveGlyph(root.card)
                size: 14
                color: root.kind === "media" ? root.accent : root.tint
            }
            Text {
                id: words
                anchors.verticalCenter: parent.verticalCenter
                text: Island.liveLabel(root.card)
                color: root.kind === "approval" || root.kind === "osd" ? root.tint : "#ffffff"
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
                width: Math.max(0, Math.min(implicitWidth, 240, root.maxWidth - 19))
            }
        }
    }
    Component { // a system notice's level (volume, brightness, battery): a short bar and the number
        id: meter
        Row {
            spacing: 7
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 46; height: 4; radius: 2
                color: Qt.rgba(1, 1, 1, 0.22)
                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, root.card.progress))
                    height: parent.height; radius: parent.radius
                    color: root.card.urgency >= 2 ? Theme.warning : "#ffffff"
                    Behavior on width { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durFast } }
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.card.value || ""
                visible: text !== ""
                color: "#ffffff"
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
        }
    }
    Component {
        id: ring
        // quota: what is left (as its page), in the warning colour once it is nearly used up
        ProgressRing {
            readonly property bool quota: root.kind === "quota"
            value: quota ? Math.max(0, 1 - root.card.progress) : root.card.progress
            size: 18
            color: quota && root.card.urgency >= 1 ? Theme.warning : root.accent
        }
    }
    Component {
        id: value
        Text {
            text: root.speed ? "↑" + root.speed.up.replace(" MB/s", "").replace(" KB/s", "K") + " ↓" + root.speed.down
                             : root.card.value
            color: root.accent
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
            width: Math.min(implicitWidth, 130)
        }
    }
}
