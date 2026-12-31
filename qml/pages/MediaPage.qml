// MediaPage: 岛仔's music page 1:1 (daozai src/pages.rs page_music / draw_music_lyrics). Everything is placed at
// 岛仔's own card coordinates, shifted so its content origin (x 44, y 13) is this page's top-left; the 335 px wide
// layout is centred when the body is wider. Two states as in 岛仔: lyrics off (62 px cover, the progress line between
// the two clock labels) and lyrics on (44 px cover, a lyrics column right of a hairline). The 「词」 button switches
// them (page state, as 岛仔's show_lyrics); the 「岛上歌词」 capsule is HX-Island's lyrics action (HXLoLi Studio's
// desktop lyrics, the nearest data we have). Volume has no data here: drawn grey as 岛仔 with no audio session.
//   MediaPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

import "island.js" as Island

Item {
    id: root
    property var card
    property QtObject hub

    // daozai constants (src/theme.rs, src/pages.rs)
    readonly property color dzWhite: "#ffffff"            // daozai src/theme.rs:26 WHITE
    readonly property color dzGray: Qt.rgba(178/255, 178/255, 186/255, 1) // daozai src/theme.rs:27 GRAY
    readonly property real dzBody: 11.5                   // daozai src/theme.rs:67 size::BODY
    readonly property real dzControlsY: 118               // daozai src/pages.rs:216 transport row centre

    readonly property var prev: Island.action(card, "prev")
    readonly property var play: Island.action(card, "play")
    readonly property var next: Island.action(card, "next")
    readonly property bool seekable: timed && !!Island.action(card, "seek")
    readonly property var lyrics: Island.action(card, "lyrics-")
    readonly property bool lyricsOn: !!lyrics && lyrics.style === "primary"
    readonly property bool timed: card.durationMs > 0
    property bool showLyrics: false // 岛仔 show_lyrics: the 「词」 button
    readonly property bool withLyrics: showLyrics
    property real nowMs: Date.now()
    readonly property real positionMs: !timed ? 0
        : Math.min(card.durationMs, card.positionMs + (card.active && card.positionAt > 0 ? (nowMs - card.positionAt) * card.rate : 0))
    readonly property real frac: timed ? Math.max(0, Math.min(1, positionMs / card.durationMs))
                                       : Math.max(0, card.progress || 0)

    // 岛仔 card coordinates -> page coordinates
    readonly property real ox: 0 // page = 岛仔 card, 419 wide (lead's page contract)
    readonly property real oy: 0
    function px(x) { return ox + x }
    function py(y) { return oy + y }

    implicitWidth: 419  // daozai bar_layout: expanded card width
    implicitHeight: 140 // BASELINE §2.1: music page is the 419×140 card

    // top bar contract: 岛仔's music page has no title and no header text buttons (BASELINE §2.1)
    readonly property string pageTitle: ""
    readonly property string pageTitleAccent: ""
    readonly property color pageTitleAccentColor: "transparent"
    readonly property var headerActions: []

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.timed && !!root.card.active
        onTriggered: root.nowMs = Date.now()
    }

    // cover: 62 px at y 13 / 44 px at y 23, radius 10 (daozai src/pages.rs:127-134)
    CardIcon {
        id: cover
        readonly property real dzSize: root.withLyrics ? 44 : 62
        x: root.px(44)
        y: root.py(root.withLyrics ? 23 : 13)
        icon: Island.glyph(root.card)
        size: dzSize
        radius: 10
        glyphScale: 0.39 * 2
    }

    // title 14 bold / 12 bold, artist size::BODY gray (daozai src/pages.rs:146-151), baselines 53/67 or 41/57
    Text {
        objectName: "mediaTitle"
        x: root.px(root.withLyrics ? 99 : 121)
        y: root.py(root.withLyrics ? 41 : 53) - baselineOffset
        width: root.withLyrics ? 123 : 220
        text: root.card.title || ""
        color: root.dzWhite
        font.pixelSize: root.withLyrics ? 12 : 14
        font.weight: Font.Bold
        elide: Text.ElideRight
        maximumLineCount: 1
    }
    Text {
        objectName: "mediaArtist"
        x: root.px(root.withLyrics ? 99 : 121)
        y: root.py(root.withLyrics ? 57 : 67) - baselineOffset
        width: root.withLyrics ? 123 : 220
        text: (root.card.subtitle || "").split(" · ")[0]
        color: root.dzGray
        font.pixelSize: root.dzBody
        elide: Text.ElideRight
        maximumLineCount: 1
    }

    // progress: gray(90) groove 3.5 px (5 on hover), white fill, knob 4.5 on hover (daozai src/pages.rs:154-201)
    Item {
        id: bar
        readonly property real bx: root.withLyrics ? 44 : 96
        readonly property real bw: root.withLyrics ? 176 : 221
        readonly property real by: root.withLyrics ? 82 : 92.6
        readonly property real th: seek.containsMouse || seek.pressed ? 5 : 3.5
        x: root.px(bx)
        y: root.py(by) - th / 2
        width: bw
        height: th
        Behavior on height { enabled: !Theme.reducedMotion; NumberAnimation { duration: 120 } }
        Rectangle { anchors.fill: parent; radius: height / 2; color: Qt.rgba(90/255, 90/255, 90/255, 1) }
        Rectangle {
            visible: root.frac > 0
            width: Math.max(parent.height, parent.width * root.frac)
            height: parent.height
            radius: height / 2
            color: root.dzWhite
        }
        Rectangle {
            visible: seek.containsMouse || seek.pressed
            width: 9; height: 9; radius: 4.5
            x: parent.width * root.frac - 4.5
            y: parent.height / 2 - 4.5
            color: root.dzWhite
        }
        MouseArea {
            id: seek
            objectName: "seekLine"
            enabled: root.seekable
            x: -4; y: parent.height / 2 - 7
            width: parent.width + 8; height: 14
            hoverEnabled: true
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onReleased: mouse => {
                const f = Math.max(0, Math.min(1, (mouse.x - 4) / bar.width))
                root.hub.activate(root.card.id, "seek:" + Math.round(f * root.card.durationMs))
            }
        }
    }
    // clock labels: 15 px white at baseline 97, x 44 / right 375; with lyrics 10 px at 100, right 220
    Text {
        x: root.px(44)
        y: root.py(root.withLyrics ? 100 : 97) - baselineOffset
        text: Island.mmss(root.positionMs)
        color: root.dzWhite
        font.pixelSize: root.withLyrics ? 10 : 15
        font.features: { "tnum": 1 }
    }
    Text {
        x: root.px(root.withLyrics ? 220 : 375) - implicitWidth
        y: root.py(root.withLyrics ? 100 : 97) - baselineOffset
        text: root.timed ? "-" + Island.mmss(Math.max(0, root.card.durationMs - root.positionMs)) : "--:--"
        color: root.dzWhite
        font.pixelSize: root.withLyrics ? 10 : 15
        font.features: { "tnum": 1 }
    }

    // lyrics column (daozai src/pages.rs:359-412): hairline gray(35) at x 233 y 32..98, text from x 246
    Rectangle {
        visible: root.withLyrics
        x: root.px(233) - 0.5; y: root.py(32)
        width: 1; height: 66
        color: Qt.rgba(35/255, 35/255, 35/255, 1)
    }
    Item {
        visible: root.withLyrics
        x: root.px(243); y: root.py(28)
        width: 136; height: 74
        clip: true
        Text { // 岛仔's empty state: 「暂无歌词」 10 px gray, centred on y 61
            x: 3
            width: 130
            y: 61 - 28 - height / 2
            text: "暂无歌词"
            color: root.dzGray
            font.pixelSize: 10
            wrapMode: Text.Wrap
        }
    }

    // transport row at y 118 (daozai src/pages.rs:216-262)
    component DzButton: B.AbstractButton {
        id: btn
        property real cx
        property real w: 30
        property string tipText
        x: root.px(cx) - w / 2
        y: root.py(root.dzControlsY) - 12
        width: w
        height: 24
        hoverEnabled: true
        B.ToolTip.visible: hovered && tipText !== ""
        B.ToolTip.text: tipText
        B.ToolTip.delay: 600
        Accessible.name: tipText
        background: Rectangle { // 12.5 radius hover disc, white alpha 20
            anchors.centerIn: parent
            width: 25; height: 25; radius: 12.5
            color: Qt.rgba(1, 1, 1, 20 / 255)
            opacity: btn.hovered ? 1 : 0
            Behavior on opacity { enabled: !Theme.reducedMotion; NumberAnimation { duration: 120 } }
        }
        scale: pressed ? 0.9 : 1
    }
    component Skip: Canvas { // paint::skip: two 9.2 x 12 triangles 8.6 apart, drawn at 0.76
        property real dir: 1
        property color ink: root.dzWhite
        anchors.centerIn: parent
        width: 20; height: 14
        onInkChanged: requestPaint()
        onPaint: {
            const g = getContext("2d"); g.reset(); g.fillStyle = ink
            const s = 0.76, cx = width / 2, cy = height / 2
            for (const k of [-1, 1]) {
                const x = k * 4.3
                g.beginPath()
                g.moveTo(cx + s * (x - dir * 4.6), cy - s * 6)
                g.lineTo(cx + s * (x + dir * 4.6), cy)
                g.lineTo(cx + s * (x - dir * 4.6), cy + s * 6)
                g.closePath(); g.fill()
            }
        }
    }

    DzButton { // 「词」 11.5 semibold, white while lyrics show
        id: lyrBtn
        objectName: "lyricsColumnToggle"
        cx: 74; w: 26
        tipText: root.showLyrics ? "隐藏歌词" : "显示歌词"
        contentItem: Text {
            text: "词"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: root.showLyrics ? root.dzWhite : root.dzGray
            font.pixelSize: root.dzBody // 11.5 rounds to 11 (pixelSize is int)
            font.weight: Font.DemiBold
        }
        onClicked: root.showLyrics = !root.showLyrics
    }
    DzButton {
        cx: 162
        enabled: !!root.prev
        tipText: root.prev ? root.prev.label : ""
        contentItem: Item { Skip { dir: -1 } }
        onClicked: root.hub.activate(root.card.id, root.prev.id)
    }
    DzButton { // paint::play_pause size 12.2: bars 0.86 * 12.2 wide, each 0.34 of that
        objectName: "playPause"
        cx: 210.5
        enabled: !!root.play
        tipText: root.play ? root.play.label : ""
        contentItem: Item {
            Row {
                visible: !!root.card.active
                anchors.centerIn: parent
                spacing: 12.2 * 0.86 * 0.32
                Rectangle { width: 12.2 * 0.86 * 0.34; height: 12.2; radius: 1; color: root.dzWhite }
                Rectangle { width: 12.2 * 0.86 * 0.34; height: 12.2; radius: 1; color: root.dzWhite }
            }
            Canvas {
                visible: !root.card.active
                anchors.centerIn: parent
                width: 14; height: 14
                onPaint: {
                    const g = getContext("2d"); g.reset(); g.fillStyle = "#ffffff"
                    const w = 12.2 * 0.86, h = 12.2, dx = w * 0.08
                    g.beginPath()
                    g.moveTo(7 - w / 2 + dx, 7 - h / 2); g.lineTo(7 + w / 2 + dx, 7); g.lineTo(7 - w / 2 + dx, 7 + h / 2)
                    g.closePath(); g.fill()
                }
            }
        }
        onClicked: root.hub.activate(root.card.id, root.play.id)
    }
    DzButton {
        cx: 258
        enabled: !!root.next
        tipText: root.next ? root.next.label : ""
        contentItem: Item { Skip { dir: 1 } }
        onClicked: root.hub.activate(root.card.id, root.next.id)
    }

    // 「岛上歌词」 capsule 68 x 20 at (279, 108), fill gray 39 on / 22 off, stroke gray 47, 10 px semibold label
    B.AbstractButton {
        id: lyricsToggle
        objectName: "lyricsToggle"
        visible: !!root.lyrics
        x: root.px(279); y: root.py(108)
        width: 68; height: 20
        hoverEnabled: true
        readonly property string tipText: root.lyricsOn ? "关闭桌面歌词" : "显示桌面歌词"
        Accessible.name: tipText
        B.ToolTip.visible: hovered
        B.ToolTip.text: tipText
        B.ToolTip.delay: 600
        background: Rectangle {
            radius: 10
            color: root.lyricsOn ? Qt.rgba(39/255, 39/255, 39/255, 1) : Qt.rgba(22/255, 22/255, 22/255, 1)
            border.width: 1
            border.color: Qt.rgba(47/255, 47/255, 47/255, 1)
        }
        contentItem: Text {
            text: "岛上歌词"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: root.lyricsOn ? root.dzWhite : root.dzGray
            font.pixelSize: 10
            font.weight: Font.DemiBold
        }
        scale: pressed ? 0.94 : 1
        onClicked: root.hub.activate(root.card.id, root.lyrics.id)
    }

    // volume at x 367, w 26: paint::speaker gray (no music audio session in HX-Island's data)
    DzButton {
        cx: 367; w: 26
        enabled: false
        tipText: "暂无可调节的音乐音频会话"
        contentItem: Item {
            Canvas {
                anchors.centerIn: parent
                width: 20; height: 14
                onPaint: {
                    const g = getContext("2d"); g.reset()
                    const s = 0.76, cx = 8, cy = 7, c = root.dzGray
                    g.fillStyle = c; g.strokeStyle = c; g.lineWidth = 1.4 * s
                    g.fillRect(cx - 7 * s, cy - 2.8 * s, 4 * s, 5.6 * s)
                    g.beginPath()
                    g.moveTo(cx - 4 * s, cy - 2.8 * s); g.lineTo(cx + 0.5 * s, cy - 6 * s)
                    g.lineTo(cx + 0.5 * s, cy + 6 * s); g.lineTo(cx - 4 * s, cy + 2.8 * s)
                    g.closePath(); g.fill()
                    g.beginPath(); g.arc(cx - 0.8 * s, cy, 5.4 * s, -0.7, 0.7); g.stroke()
                    g.globalAlpha = 0.6
                    g.beginPath(); g.arc(cx - 0.8 * s, cy, 8.5 * s, -0.7, 0.7); g.stroke()
                }
            }
        }
    }
}
