// MediaPage: now playing, laid out like the iPhone's expanded music island: 56 px art, white title, 60 % artist,
// still song bars in the accent colour, a thin white progress line with elapsed / remaining, and white transport
// glyphs with nothing behind them.
//   MediaPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    property bool lively: false
    readonly property var prev: Island.action(card, "prev")
    readonly property var play: Island.action(card, "play")
    readonly property var next: Island.action(card, "next")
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
        LevelBars {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 4
            level: 0.95
            seed: Island.seed(root.card.title)
            active: !!root.card.active
            bars: 5; barWidth: 3; maxHeight: 18
            color: Theme.brand
            pulseMs: root.lively && root.card.active ? 300 : 0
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
            Layout.fillWidth: true
            implicitHeight: 5
            progress: root.card.progress
            position: root.card.positionMs
            duration: root.card.durationMs
            rate: root.card.rate
            updatedAt: root.card.positionAt
            playing: !!root.card.active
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
