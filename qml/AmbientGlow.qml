// AmbientGlow: the playing song's light shining out of the island: three soft halos in the album art's colours
// (ArtPalette) behind the black shape, each lit by one band of the sound (AudioLevels.glow from Spectrum's light
// envelopes: under = low, left = mid, right = high). A hit brightens its halo and pushes it outward; a quiet band
// is dark, silence is dark; a song without a cover glows a dim grey at about a third of the strength. Each halo is
// one cached nine-patch image (image://glow), so a frame only moves and fades three images. It stays inside the
// surface: `roomX` / `roomY` are the px free beside and below the shape.
// Asks for levels only while it has a playing song and its window is on screen; draws nothing when paused.
//   AmbientGlow { shape: shell; card: playingSong; audio: audioLevels; palette: artPalette; roomX: 30; roomY: 7 }
import QtQuick
import HxUi

Item {
    id: root
    property QtObject audio: null
    property QtObject palette: null
    property Item shape: null
    property var card: null // a playing song, or null
    property real roomX: 30
    property real roomY: 16
    readonly property bool wanted: !!card && !!audio && !!shape && (!Window.window || Window.window.visible)
    // no cover to take colours from: a dim neutral light, so a song without art does not flood the island in brand
    readonly property var artColors: wanted && palette ? palette.colors(card.icon || "") : []
    readonly property bool fromArt: artColors.length >= 3
    readonly property real strength: fromArt ? 1 : 0.35
    readonly property var colors: {
        const grey = Theme.mutedForeground.toString()
        return fromArt ? artColors : [grey, grey, grey]
    }
    readonly property var glow: audio ? audio.glow : []
    readonly property int bleedX: Math.max(1, Math.min(16, Math.floor(roomX * 0.5)))
    readonly property int bleedY: Math.max(1, Math.min(16, Math.floor(roomY - 1)))
    readonly property real kx: Math.max(0, Math.min(1, (roomX - bleedX) / 28))
    readonly property real ky: Math.max(0, Math.min(1, (roomY - bleedY) / 8))
    readonly property int r: shape ? Math.max(4, Math.floor(Math.min(shape.radius, shape.height / 2, shape.width / 2) / 4) * 4) : 4

    x: shape ? shape.x : 0
    y: shape ? shape.y : 0
    width: shape ? shape.width : 0
    height: shape ? shape.height : 0
    opacity: wanted && audio.available && audio.audible ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.durSlow * 1.5 } }
    visible: opacity > 0

    onWantedChanged: if (audio) audio.request(root, wanted, wanted ? card.id || "" : "")
    Component.onCompleted: if (wanted) audio.request(root, true, card.id || "")
    Component.onDestruction: if (audio) audio.request(root, false)

    Repeater {
        model: root.visible ? 3 : 0
        BorderImage {
            required property int index
            readonly property real growX: (root.glow[4 * index + 3] || 0) * root.kx
            readonly property real growY: (root.glow[4 * index + 3] || 0) * root.ky
            x: -root.bleedX - growX + (root.glow[4 * index + 1] || 0) * root.kx
            y: -root.bleedY - growY + (root.glow[4 * index + 2] || 0) * root.ky
            width: root.width + 2 * (root.bleedX + growX)
            height: root.height + 2 * (root.bleedY + growY)
            opacity: (root.glow[4 * index] || 0) * root.strength
            source: "image://glow/" + String(root.colors[index]).slice(1) + "?r=" + root.r + "&x=" + root.bleedX + "&y=" + root.bleedY
            border.left: root.r + root.bleedX
            border.right: root.r + root.bleedX
            border.top: root.r + root.bleedY
            border.bottom: root.r + root.bleedY
            smooth: true
        }
    }
}
