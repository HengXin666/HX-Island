// MediaPage: 「音乐播放」, laid out as 岛仔's music page (docs/images/music.png, src/pages.rs page_music) in the
// frame's content area (about 440 x 110, filled, never grown): left column the rounded album art, the bold title
// and the grey artist, the progress line with elapsed and -remaining under its ends; a thin divider; right column
// the lyric line (card.detail.lyrics {prev, line, next} when a provider sends them, else 「暂无歌词」). Bottom row,
// as 岛仔: 「词」 (HXLoLi Studio's desktop lyrics: on white, off grey; there while the card is Studio's, playing or
// paused; a tap sends lyrics on / off) | prev | play / pause | next | 「岛上歌词」 pill (shows or hides the lyric
// column on the island; off gives the left column the whole width) | volume (live when the card has a volume
// action: a click mutes or unmutes, the wheel steps 5%). Long titles and artists elide on one line. The song's level is the ambient light around the island
// (AmbientGlow, the frame's), not drawn here.
//   MediaPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

import "island.js" as Island

Item {
    id: root
    property var card
    property QtObject hub
    property var titleParts: ["音乐", "播放"]
    property color accent: Theme.chart4
    property bool islandLyrics: true // the 「岛上歌词」 pill: the lyric column on this page
    readonly property var prev: Island.action(card, "prev")
    readonly property var play: Island.action(card, "play")
    readonly property var next: Island.action(card, "next")
    readonly property var volume: Island.action(card, "volume")
    readonly property bool seekable: timed && !!Island.action(card, "seek")
    readonly property var lyrics: Island.action(card, "lyrics-")
    readonly property bool lyricsOn: !!lyrics && lyrics.style === "primary"
    readonly property var lyricLines: card && card.detail && card.detail.lyrics ? card.detail.lyrics : null
    readonly property bool timed: card.durationMs > 0
    readonly property bool hasArt: Island.picture(card.icon || "")
    property real nowMs: Date.now()
    readonly property real positionMs: !timed ? 0
        : Math.min(card.durationMs, card.positionMs + (card.active && card.positionAt > 0 ? (nowMs - card.positionAt) * card.rate : 0))
    // 岛仔's grey (theme.rs GRAY) and the lyric column's divider (gray 35)
    readonly property color grey: "#b2b2ba"
    readonly property color faint: "#8e8e93"
    // positions are 岛仔's, measured on music.png in a 440 px content area and scaled to what the frame gives
    readonly property real fx: width / 440
    readonly property real ctrlH: 24
    readonly property real upperH: height - ctrlH - 4
    readonly property real artSize: Math.round(Math.max(36, Math.min(56, upperH * 0.6)))
    readonly property real leftW: islandLyrics ? Math.round(238 * fx) : width - Math.round(15 * fx)
    readonly property real divX: Math.round(248 * fx)
    // 岛仔's clock: two-digit minutes (01:06, -02:53)
    function clock(ms) {
        const t = Island.mmss(ms)
        return t.indexOf(":") === 1 ? "0" + t : t
    }
    implicitWidth: 440
    implicitHeight: 110
    clip: true

    // the clock labels tick once a second, only while this page is shown and the song plays
    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.timed && !!root.card.active
        onTriggered: root.nowMs = Date.now()
    }

    // ---- left column: art, title, artist, progress ----
    Item {
        id: left
        x: Math.round(15 * root.fx)
        y: 0
        width: root.leftW - x
        height: root.upperH

        Rectangle { // no album picture: a rounded square in the page's colour with the note, as 岛仔's stand-in
            id: artBox
            width: root.artSize
            height: root.artSize
            radius: Math.round(root.artSize * 0.23)
            color: root.hasArt ? "transparent" : root.accent
            CardIcon {
                anchors.centerIn: parent
                icon: root.hasArt ? root.card.icon : (root.card.kind === "video" ? "film" : "music")
                size: root.hasArt ? root.artSize : Math.round(root.artSize * 0.5)
                radius: parent.radius
                glyphScale: 1
            }
        }
        Column {
            anchors.left: artBox.right
            anchors.leftMargin: 12
            anchors.right: parent.right
            anchors.verticalCenter: artBox.verticalCenter
            spacing: 3
            Text {
                objectName: "mediaTitle"
                width: parent.width
                text: root.card.title || ""
                color: "#ffffff"
                font.pixelSize: Theme.fontLarge
                font.weight: Font.Bold
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Text {
                objectName: "mediaArtist"
                width: parent.width
                visible: text !== ""
                text: (root.card.subtitle || "").split(" · ")[0]
                color: root.grey
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }

        LiveProgress {
            id: progress
            visible: root.timed || root.card.progress >= 0
            y: artBox.height + Math.round((root.upperH - artBox.height - 18) / 2) - 2
            width: parent.width
            implicitHeight: seek.containsMouse || seek.pressed ? 5 : 3.5
            color: "#ffffff"
            trackColor: "#5a5a5a"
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
                anchors.margins: -7
                hoverEnabled: true
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onReleased: mouse => {
                    const f = Math.max(0, Math.min(1, (mouse.x - 7) / progress.width))
                    root.hub.activate(root.card.id, "seek:" + Math.round(f * root.card.durationMs))
                }
            }
        }
        Text {
            visible: root.timed
            anchors.left: parent.left
            anchors.top: progress.bottom
            anchors.topMargin: 4
            text: root.clock(root.positionMs)
            color: "#ffffff"
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
        }
        Text {
            visible: root.timed
            anchors.right: parent.right
            anchors.top: progress.bottom
            anchors.topMargin: 4
            text: "-" + root.clock(Math.max(0, root.card.durationMs - root.positionMs))
            color: "#ffffff"
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
        }
    }

    // ---- divider and the lyric column ----
    Rectangle {
        visible: root.islandLyrics
        x: root.divX
        y: Math.round(root.upperH * 0.08)
        width: 1
        height: Math.round(root.upperH * 0.84)
        color: "#2c2c2e"
    }
    Item {
        id: lyricCol
        objectName: "lyricColumn"
        visible: root.islandLyrics
        x: Math.round(271 * root.fx)
        width: root.width - x
        height: root.upperH
        clip: true
        Text {
            objectName: "noLyrics"
            visible: !root.lyricLines || !root.lyricLines.line
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            text: "暂无歌词"
            color: root.faint
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Column {
            visible: !!root.lyricLines && !!root.lyricLines.line
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            spacing: 4
            Text {
                width: parent.width
                visible: text !== ""
                text: root.lyricLines ? (root.lyricLines.prev || "") : ""
                color: root.faint
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Text {
                objectName: "lyricLine"
                width: parent.width
                text: root.lyricLines ? (root.lyricLines.line || "") : ""
                color: "#ffffff"
                font.pixelSize: Theme.fontBody
                font.weight: Font.Bold
                wrapMode: Text.WrapAnywhere
                elide: Text.ElideRight
                maximumLineCount: 2
            }
            Text {
                width: parent.width
                visible: text !== ""
                text: root.lyricLines ? (root.lyricLines.next || "") : ""
                color: root.faint
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }
    }

    // ---- bottom row: 词 | prev play next | 岛上歌词 | volume, at 岛仔's x positions (74 / 162 210.5 258 / 279-347 / 367) ----
    Item {
        id: controls
        y: root.height - root.ctrlH
        width: root.width
        height: root.ctrlH

        B.AbstractButton {
            id: lyricsToggle
            objectName: "lyricsToggle"
            // HXLoLi Studio's desktop lyrics: 「词」 white while they are on, grey while off
            readonly property bool filled: root.lyricsOn
            readonly property string tipText: filled ? "隐藏桌面歌词" : "显示桌面歌词"
            visible: !!root.lyrics
            x: Math.round(51 * root.fx - width / 2)
            anchors.verticalCenter: parent.verticalCenter
            implicitWidth: 30
            implicitHeight: 24
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: tipText
            B.ToolTip.visible: hovered
            B.ToolTip.text: tipText
            B.ToolTip.delay: 600
            background: Rectangle {
                radius: height / 2
                color: lyricsToggle.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                FocusRing { shown: lyricsToggle.visualFocus; radius: parent.radius + 3 }
            }
            contentItem: Text {
                text: "词"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: lyricsToggle.filled ? "#ffffff" : root.faint
                font.pixelSize: Theme.fontTitle
                font.weight: Font.Bold
                scale: lyricsToggle.pressed ? 0.92 : 1
            }
            onClicked: root.hub.activate(root.card.id, root.lyrics.id)
        }

        GlyphButton {
            enabled: !!root.prev
            x: Math.round(161 * root.fx - width / 2)
            anchors.verticalCenter: parent.verticalCenter
            glyph: "backward-fill"; size: 27; tip: root.prev ? root.prev.label : ""
            onClicked: root.hub.activate(root.card.id, root.prev.id)
        }
        GlyphButton {
            objectName: "playPause"
            enabled: !!root.play
            x: Math.round(root.width / 2 - width / 2)
            anchors.verticalCenter: parent.verticalCenter
            glyph: root.card.active ? "pause-fill" : "play-fill"; size: 30; tip: root.play ? root.play.label : ""
            onClicked: root.hub.activate(root.card.id, root.play.id)
        }
        GlyphButton {
            enabled: !!root.next
            x: Math.round(278 * root.fx - width / 2)
            anchors.verticalCenter: parent.verticalCenter
            glyph: "forward-fill"; size: 27; tip: root.next ? root.next.label : ""
            onClicked: root.hub.activate(root.card.id, root.next.id)
        }

        B.AbstractButton {
            id: islandPill
            objectName: "islandLyricsPill"
            x: Math.round(306 * root.fx)
            anchors.verticalCenter: parent.verticalCenter
            implicitWidth: Math.round(84 * root.fx)
            implicitHeight: 24
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            readonly property string tipText: root.islandLyrics ? "收起岛上歌词" : "在岛上显示歌词"
            Accessible.name: tipText
            B.ToolTip.visible: hovered
            B.ToolTip.text: tipText
            B.ToolTip.delay: 600
            background: Rectangle {
                radius: height / 2
                color: root.islandLyrics ? (islandPill.hovered ? "#333335" : "#2c2c2e")
                                         : (islandPill.hovered ? "#1f1f21" : "#161618")
                border.width: 1
                border.color: "#2f2f31"
                opacity: islandPill.pressed ? 0.8 : 1
                FocusRing { shown: islandPill.visualFocus; radius: parent.radius + 3 }
            }
            contentItem: Text {
                text: "岛上歌词"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: root.islandLyrics ? "#ffffff" : root.faint
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            onClicked: root.islandLyrics = !root.islandLyrics
        }

        GlyphButton {
            id: volumeButton
            objectName: "volumeButton"
            enabled: !!root.volume
            x: Math.min(root.width - width, Math.round(415 * root.fx - width / 2))
            anchors.verticalCenter: parent.verticalCenter
            iconName: root.volume && root.volume.icon ? root.volume.icon : "volume-2"; size: 20
            tip: root.volume ? root.volume.label : ""
            // a click mutes or goes back; the wheel over it steps 5% a notch instead of flipping the page
            onClicked: root.hub.activate(root.card.id, root.volume.id)
            WheelHandler {
                enabled: volumeButton.enabled
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                property real acc: 0
                onWheel: event => {
                    acc += event.angleDelta.y
                    const notches = Math.trunc(acc / 120)
                    if (notches !== 0) {
                        root.hub.activate(root.card.id, "volume:" + (notches > 0 ? "+" : "-") + Math.abs(notches) * 5)
                        acc -= notches * 120
                    }
                    event.accepted = true
                }
            }
        }
    }
}
