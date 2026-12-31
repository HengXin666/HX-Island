// MediaPage: now playing, laid out like 岛仔's music page without its lyrics column (HXLoLi Studio draws the lyrics
// on the desktop, the island only switches them): 60 px art, bold white title and grey artist on one line each, a
// thin white progress line with elapsed / remaining under its ends, then the transport centred on its own row. The
// row's right end is HXLoLi Studio's 「歌词」 switch (captions glyph and label, white while its desktop lyrics are on;
// a tap sends lyrics on / off), there while the card is Studio's, playing or paused. The song's level is the ambient
// light around the island (AmbientGlow), not drawn on the page.
//   MediaPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Controls.Basic as B
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    readonly property var prev: Island.action(card, "prev")
    readonly property var play: Island.action(card, "play")
    readonly property var next: Island.action(card, "next")
    readonly property bool seekable: timed && !!Island.action(card, "seek")
    readonly property var lyrics: Island.action(card, "lyrics-")
    readonly property bool lyricsOn: !!lyrics && lyrics.style === "primary"
    readonly property bool timed: card.durationMs > 0
    property real nowMs: Date.now()
    readonly property real positionMs: !timed ? 0
        : Math.min(card.durationMs, card.positionMs + (card.active && card.positionAt > 0 ? (nowMs - card.positionAt) * card.rate : 0))
    readonly property color dim: Qt.rgba(1, 1, 1, 0.55)
    spacing: Theme.space3

    // the clock labels tick once a second, only while this page is shown and the song plays
    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.timed && !!root.card.active
        onTriggered: root.nowMs = Date.now()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space3 + 2
        CardIcon {
            icon: Island.glyph(root.card)
            size: 60
            radius: Theme.radiusMd
            glyphScale: 0.5
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 3
            Text {
                objectName: "mediaTitle"
                Layout.fillWidth: true
                text: root.card.title || ""
                color: "#ffffff"
                font.pixelSize: Theme.fontLarge
                font.weight: Font.Bold
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Text {
                objectName: "mediaArtist"
                Layout.fillWidth: true
                visible: text !== ""
                text: (root.card.subtitle || "").split(" · ")[0]
                color: Qt.rgba(1, 1, 1, 0.6)
                font.pixelSize: Theme.fontBody
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }
    }

    ColumnLayout { // the progress line with the clock under its two ends
        Layout.fillWidth: true
        Layout.topMargin: Theme.space1
        spacing: 5
        visible: root.timed || root.card.progress >= 0
        LiveProgress {
            id: progress
            Layout.fillWidth: true
            implicitHeight: seek.containsMouse || seek.pressed ? 6 : 4
            progress: root.card.progress
            position: root.card.positionMs
            duration: root.card.durationMs
            rate: root.card.rate
            updatedAt: root.card.positionAt
            playing: !!root.card.active
            MouseArea { // click or drag along the line to jump there
                id: seek
                objectName: "seekLine"
                enabled: root.seekable
                anchors.fill: parent
                anchors.margins: -8
                hoverEnabled: true
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onReleased: mouse => {
                    const f = Math.max(0, Math.min(1, (mouse.x - 8) / progress.width))
                    root.hub.activate(root.card.id, "seek:" + Math.round(f * root.card.durationMs))
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: root.timed
            Text {
                text: Island.mmss(root.positionMs)
                color: root.dim
                font.pixelSize: Theme.fontCaption
                font.features: { "tnum": 1 }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "-" + Island.mmss(Math.max(0, root.card.durationMs - root.positionMs))
                color: root.dim
                font.pixelSize: Theme.fontCaption
                font.features: { "tnum": 1 }
            }
        }
    }

    // transport centred; the two side slots share what is left equally, so the lyrics switch on the right does not
    // pull the play button off centre
    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space2
        Item { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: lyricsToggle.visible ? lyricsToggle.implicitWidth : 0 }
        RowLayout {
            spacing: Theme.space6
            GlyphButton {
                enabled: !!root.prev
                glyph: "backward-fill"; size: 24; tip: root.prev ? root.prev.label : ""
                onClicked: root.hub.activate(root.card.id, root.prev.id)
            }
            GlyphButton {
                objectName: "playPause"
                enabled: !!root.play
                glyph: root.card.active ? "pause-fill" : "play-fill"; size: 32; tip: root.play ? root.play.label : ""
                onClicked: root.hub.activate(root.card.id, root.play.id)
            }
            GlyphButton {
                enabled: !!root.next
                glyph: "forward-fill"; size: 24; tip: root.next ? root.next.label : ""
                onClicked: root.hub.activate(root.card.id, root.next.id)
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.minimumWidth: lyricsToggle.visible ? lyricsToggle.implicitWidth : 0
            implicitHeight: lyricsToggle.implicitHeight
            B.AbstractButton {
                id: lyricsToggle
                objectName: "lyricsToggle"
                // on: a white pill with dark ink, as HX-UI's filled GlyphButton (the switch that says yes); off: the
                // same pill outlined, so it reads as a switch either way
                readonly property bool filled: root.lyricsOn
                readonly property color ink: filled ? "#000000" : Qt.rgba(1, 1, 1, 0.75)
                visible: !!root.lyrics
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                implicitHeight: 28
                implicitWidth: lyricsRow.implicitWidth + 2 * Theme.space3
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.name: tipText
                readonly property string tipText: filled ? "隐藏桌面歌词" : "显示桌面歌词"
                B.ToolTip.visible: hovered
                B.ToolTip.text: tipText
                B.ToolTip.delay: 600
                background: Rectangle {
                    radius: height / 2
                    color: lyricsToggle.filled ? "#ffffff"
                         : lyricsToggle.hovered ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.08)
                    border.width: lyricsToggle.filled ? 0 : 1
                    border.color: Qt.rgba(1, 1, 1, 0.18)
                    opacity: lyricsToggle.pressed ? 0.8 : 1
                    Behavior on color { enabled: !Theme.reducedMotion; ColorAnimation { duration: Theme.durFast } }
                    FocusRing { shown: lyricsToggle.visualFocus; radius: parent.radius + 3 }
                }
                contentItem: Item {
                    scale: lyricsToggle.pressed ? 0.94 : 1
                    Behavior on scale { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durFast } }
                    Row {
                        id: lyricsRow
                        anchors.centerIn: parent
                        spacing: 5
                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "captions"
                            size: 15
                            color: lyricsToggle.ink
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "歌词"
                            color: lyricsToggle.ink
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                        }
                    }
                }
                onClicked: root.hub.activate(root.card.id, root.lyrics.id)
            }
        }
    }
}
