// MediaPage: now playing, laid out like the iPhone's expanded music island: 56 px art, white title, 60 % artist, a thin
// white progress line with elapsed / remaining, and white transport glyphs with nothing behind them. The song's level
// is the ambient light around the island (AmbientGlow), not drawn on the page. HXLoLi Studio's card also has a
// 「桌面歌词」 pill at the end of the title row, white while its desktop lyrics are on (tap sends lyrics on / off).
//   MediaPage { card: activity; hub: Hub }
import QtQuick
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
        spacing: 14
        CardIcon {
            icon: Island.glyph(root.card)
            size: 56
            radius: 12
            glyphScale: 0.5
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                Layout.fillWidth: true
                text: root.card.title || ""
                color: "#ffffff"
                font.pixelSize: Theme.fontLarge + 1
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: (root.card.subtitle || "").split(" · ")[0]
                color: Qt.rgba(1, 1, 1, 0.6)
                font.pixelSize: Theme.fontLarge
                elide: Text.ElideRight
            }
        }
        GlyphButton {
            objectName: "lyricsToggle"
            visible: !!root.lyrics
            text: root.lyrics ? root.lyrics.label : ""
            size: Theme.fontSmall
            filled: root.lyricsOn
            color: root.lyricsOn ? "#ffffff" : Qt.rgba(1, 1, 1, 0.55)
            tip: root.lyricsOn ? "隐藏桌面歌词" : "显示桌面歌词"
            onClicked: root.hub.activate(root.card.id, root.lyrics.id)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 2
        spacing: 10
        visible: root.timed || root.card.progress >= 0
        Text {
            text: Island.mmss(root.positionMs)
            color: Qt.rgba(1, 1, 1, 0.55)
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
        }
        LiveProgress {
            id: progress
            Layout.fillWidth: true
            implicitHeight: seek.containsMouse || seek.pressed ? 7 : 5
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
        Text {
            text: "-" + Island.mmss(Math.max(0, root.card.durationMs - root.positionMs))
            color: Qt.rgba(1, 1, 1, 0.55)
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
        }
    }
    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: 36
        GlyphButton {
            enabled: !!root.prev
            glyph: "backward-fill"; size: 26; tip: root.prev ? root.prev.label : ""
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
            glyph: "forward-fill"; size: 26; tip: root.next ? root.next.label : ""
            onClicked: root.hub.activate(root.card.id, root.next.id)
        }
    }
}
