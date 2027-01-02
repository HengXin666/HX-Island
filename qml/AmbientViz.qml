// AmbientViz: the music ambient light's HX-UI-Qt styles (#173). These are HX-UI-Qt's own visualisers, used as they
// are, fed by HX-UI-Qt's HxAudioAnalyzer (AudioLevels.analyzer: the same PipeWire capture, analysed by HX-UI-Qt's
// SpectrumCore), so bars, peak caps, the kick swell, the beat halo and the waveform move exactly as in HX-UI-Qt:
//   hxring   圆环频谱  CircularSpectrum (radial bars round the album cover, the ring kicking with the bass drum)
//   hxbars   频谱柱    SpectrumBars "bars" with peak caps
//   hxcenter 中心频谱  SpectrumBars "center" (bass in the middle, mirrored)
//   hxmirror 镜像频谱  SpectrumBars "mirror" (up and down from a line)
//   hxbeat   节拍光晕  BeatPulse, plus a light band on the screen edge that flashes on every kick
//   hxwaves  和声波    HarmonicWaves (bass / mid / treble layers)
//   hxscope  示波器    Oscilloscope (the waveform)
// `edge` says where it draws: "area" fills the item (下半屏 / 全屏: the circle in the middle, the bars along the
// bottom), "top" / "bottom" / "left" / "right" is a strip on that screen edge, drawn so it grows inward from the edge.
// `intensity` 0.1..2 sizes and brightens it, `sensitivity` 0.5..2 scales what the analyzer measured. Nothing is made
// and nothing asks for capture unless a song plays and `on`: an idle island draws no frame here.
//   AmbientViz { audio: audioLevels; analyzer: audioLevels.analyzer; card: song; style: "hxring"; edge: "area" }
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

Item {
    id: root
    property var audio: null           // AudioLevels (request / available / audible), or DemoAudio in the preview
    property QtObject analyzer: null   // an HxAudioAnalyzer
    property var card: null            // the playing song, or null
    property bool on: true
    property string style: "hxring"
    property string edge: "area"       // area | top | bottom | left | right
    property real intensity: 0.7       // 0.1 .. 2
    property real sensitivity: 1       // 0.5 .. 2
    property var colors: ["#8b6cff", "#3ad0ff", "#ff5c8a"]
    property url cover: card && card.icon ? card.icon : "" // the album art (the media card's icon)

    readonly property bool wanted: on && !!card && !!audio && (!Window.window || Window.window.visible)
    readonly property bool live: wanted && !!analyzer && !!audio.available && !!audio.audible
    readonly property real k: Math.max(0.1, Math.min(2, intensity))
    readonly property real sens: Math.max(0.5, Math.min(2, sensitivity))
    readonly property real grow: 0.5 + 0.5 * k                 // size: x1 at 100 %, x1.5 at 200 %
    readonly property real bright: Math.min(1, 0.35 + 0.65 * k) // opacity: full from 100 %
    readonly property color c1: colors[0] || "#8b6cff"
    readonly property color c2: colors[2] || colors[1] || colors[0] || "#3ad0ff"

    // the analyzer's frame, times the sensitivity
    function scaled(list, lim) {
        const out = new Array(list ? list.length : 0)
        for (let i = 0; i < out.length; ++i)
            out[i] = Math.max(-lim, Math.min(lim, list[i] * root.sens))
        return out
    }
    readonly property var bands: live ? scaled(analyzer.bands, 1) : []
    readonly property var peaks: live ? scaled(analyzer.peaks, 1) : []
    readonly property var wave: live ? scaled(analyzer.waveform, 1) : []
    readonly property real kick: live ? Math.min(1, analyzer.kick * sens) : 0
    readonly property real beatPulse: live ? Math.min(1, analyzer.beatPulse * sens) : 0
    readonly property var layers: live ? [Math.min(1, analyzer.bass * sens * 1.15), Math.min(1, analyzer.mid * sens * 1.15),
                                          Math.min(1, analyzer.treble * sens * 1.15)] : [0, 0, 0]

    onWantedChanged: if (audio && audio.request) audio.request(root, wanted, wanted ? card.id || "" : "")
    readonly property string sourceId: card ? card.id || "" : ""
    onSourceIdChanged: if (wanted && audio && audio.request) audio.request(root, true, sourceId)
    Component.onCompleted: if (wanted && audio.request) audio.request(root, true, card.id || "")
    Component.onDestruction: if (audio && audio.request) audio.request(root, false, "")

    opacity: live ? bright : 0
    Behavior on opacity { NumberAnimation { duration: 450 } }
    visible: opacity > 0

    // ---- a strip on a screen edge: `box` is len x depth, its bottom on the screen edge ----
    readonly property bool strip: edge !== "area"
    readonly property bool across: edge === "top" || edge === "bottom"
    Item {
        id: box
        visible: root.strip
        width: root.across ? root.width : root.height
        height: root.across ? root.height : root.width
        x: (root.width - width) / 2
        y: (root.height - height) / 2
        rotation: ({ bottom: 0, top: 180, left: 90, right: -90 })[root.edge] || 0

        Loader {
            anchors.fill: parent
            active: root.strip && root.visible
            sourceComponent: root.style === "hxwaves" ? waves : root.style === "hxscope" ? scope
                           : root.style === "hxbeat" ? beatBand : edgeBars
        }
    }
    Component {
        id: edgeBars
        Item {
            SpectrumBars {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Math.min(parent.height, parent.height * 0.75 * root.grow)
                values: root.bands
                peaks: root.peaks
                showPeaks: root.style === "hxbars"
                style: root.style === "hxbars" ? "bars" : root.style === "hxmirror" ? "mirror" : "center"
                color: root.c1
                color2: root.c2
                peakColor: Qt.lighter(root.c2, 1.4)
                scale: 1 + 0.06 * root.kick // the kick lifts the whole row, as CircularSpectrum's ring
                transformOrigin: Item.Bottom
            }
        }
    }
    Component {
        id: beatBand
        Item {
            Rectangle { // the edge lights up on every kick and falls off inward
                anchors.bottom: parent.bottom
                width: parent.width
                height: parent.height * (0.35 + 0.65 * root.beatPulse) * Math.min(1, root.grow)
                opacity: 0.15 + 0.85 * root.beatPulse
                gradient: Gradient {
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 0.6; color: Qt.rgba(root.c1.r, root.c1.g, root.c1.b, 0.35) }
                    GradientStop { position: 1; color: Qt.rgba(root.c2.r, root.c2.g, root.c2.b, 0.95) }
                }
            }
        }
    }
    Component {
        id: waves
        HarmonicWaves {
            levels: root.layers
            playing: root.live
            colors: [root.c1, root.c2, Qt.lighter(root.c1, 1.3)]
            lineWidth: 2 * root.grow
        }
    }
    Component {
        id: scope
        Oscilloscope {
            values: root.wave
            color: root.c1
            color2: root.c2
            lineWidth: 2 * root.grow
            showAxis: false
        }
    }

    // ---- an area (下半屏 / 全屏): the circle in the middle, bars / waves along the bottom ----
    Loader {
        anchors.fill: parent
        active: !root.strip && root.visible
        sourceComponent: Item {
            id: area
            readonly property real side: Math.min(width, height)
            CircularSpectrum {
                visible: root.style === "hxring"
                anchors.centerIn: parent
                width: Math.min(area.side, area.side * 0.62 * root.grow)
                height: width
                values: visible ? root.bands : []
                peaks: root.peaks
                kick: root.kick
                beatPulse: root.beatPulse
                playing: root.live
                cover: root.cover
                color: root.c1
                color2: root.c2
            }
            BeatPulse {
                visible: root.style === "hxbeat"
                anchors.centerIn: parent
                width: area.side * 0.7 * root.grow
                height: width
                pulse: root.beatPulse
                color: root.c1
                swell: 0.14 * root.k
            }
            Rectangle { // 节拍光晕: the bottom edge flashes with the kick too
                visible: root.style === "hxbeat"
                anchors.bottom: parent.bottom
                width: parent.width
                height: parent.height * 0.25 * (0.4 + 0.6 * root.beatPulse) * root.grow
                opacity: 0.15 + 0.85 * root.beatPulse
                gradient: Gradient {
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 1; color: Qt.rgba(root.c2.r, root.c2.g, root.c2.b, 0.9) }
                }
            }
            SpectrumBars {
                visible: root.style === "hxbars" || root.style === "hxcenter" || root.style === "hxmirror"
                width: parent.width
                height: Math.min(parent.height, parent.height * (root.style === "hxmirror" ? 0.5 : 0.4) * root.grow)
                anchors.bottom: root.style === "hxmirror" ? undefined : parent.bottom
                anchors.verticalCenter: root.style === "hxmirror" ? parent.verticalCenter : undefined
                values: visible ? root.bands : []
                peaks: root.peaks
                showPeaks: root.style === "hxbars"
                style: root.style === "hxbars" ? "bars" : root.style === "hxmirror" ? "mirror" : "center"
                color: root.c1
                color2: root.c2
                peakColor: Qt.lighter(root.c2, 1.4)
                scale: 1 + 0.05 * root.kick
                transformOrigin: root.style === "hxmirror" ? Item.Center : Item.Bottom
            }
            HarmonicWaves {
                visible: root.style === "hxwaves"
                anchors.bottom: parent.bottom
                width: parent.width
                height: Math.min(parent.height, parent.height * 0.4 * root.grow)
                levels: root.layers
                playing: root.live
                colors: [root.c1, root.c2, Qt.lighter(root.c1, 1.3)]
                lineWidth: 2.5 * root.grow
            }
            Oscilloscope {
                visible: root.style === "hxscope"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.min(parent.height, parent.height * 0.35 * root.grow)
                values: visible ? root.wave : []
                color: root.c1
                color2: root.c2
                lineWidth: 2.5 * root.grow
                showAxis: false
            }
        }
    }
}
