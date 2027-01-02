// AmbientPreview: a small screen with the island at its top and the ambient light where the user put it: around the
// island, on the four screen edges, over the lower half, or over the whole screen (#173), in the chosen style,
// intensity, sensitivity and colours. The settings window's 氛围光 preview (it follows every control live) and the
// PR's shots. It plays HX-UI-Qt's synthesised 120 BPM demo track through an HxAudioAnalyzer (silent: nothing is
// heard), so the preview moves exactly as the real light does on HX-UI-Qt's analyzer; `running: false` and `position`
// (ms) give still frames. An island style (ring, halo, ...) draws with AmbientLight, an HX-UI-Qt style with AmbientViz.
//   AmbientPreview { placement: "full"; style: "hxring"; intensity: 1.4; sensitivity: 1; colors: [...] }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import HxUi
import "dzshape.js" as DzShape

Item {
    id: root
    property string placement: "island" // island | edges | lower | full (bottom = lower)
    property string style: "hxring"
    property real intensity: 0.7
    property real sensitivity: 1
    property var colors: ["#ff8a5c", "#8b6cff", "#3ad0ff"]
    property color wallpaper: "#2b3140"
    property bool running: visible
    property real position: 0 // ms into the demo track, for still frames (running: false)
    readonly property QtObject analyzer: demoAn
    implicitWidth: 300
    implicitHeight: 172
    clip: true

    readonly property string place: placement === "bottom" ? "lower" : placement
    readonly property bool hx: style.indexOf("hx") === 0
    // around the island HX-UI-Qt's styles become their outline counterparts (as on the island itself)
    readonly property string islandStyle: ({ hxring: "ring", hxbars: "bars", hxcenter: "bars", hxmirror: "bars", hxbeat: "ripple",
                                             hxwaves: "ribbon", hxscope: "halo", glow: "halo" })[style] || style
    readonly property string lineStyle: style === "glow" ? "halo" : style
    readonly property real islandW: Math.min(118, width * 0.39)
    readonly property real islandH: islandW * 26 / 118
    readonly property rect box: Qt.rect((width - islandW) / 2, 0, islandW, islandH)
    readonly property real perimeter: 2 * (width + height)

    HxAudioAnalyzer {
        id: demoAn
        active: root.visible
        playing: root.running && root.visible
        Component.onCompleted: loadDemo()
    }
    onPositionChanged: if (!running) demoAn.position = position
    DemoAudio { id: stub } // available / audible / request() for the lights: it captures nothing

    Rectangle { // the desktop
        anchors.fill: parent
        radius: 6
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.lighter(root.wallpaper, 1.25) }
            GradientStop { position: 1; color: Qt.darker(root.wallpaper, 1.35) }
        }
    }
    Rectangle { // a window on it, so the light reads against content
        x: parent.width * 0.16; y: parent.height * 0.3; width: parent.width * 0.5; height: parent.height * 0.5
        radius: 5; color: "#1c2029"; opacity: 0.85
    }

    AmbientLight { // around the island, under it
        anchors.fill: parent
        visible: root.place === "island"
        on: visible
        audio: stub; analyzer: demoAn; card: stub.card
        style: root.islandStyle; intensity: root.intensity; sensitivity: root.sensitivity; colors: root.colors
        track: "island"; islandBox: root.box; reach: Math.max(5, root.islandH * 0.42)
    }
    Repeater { // four edges, one ring
        model: root.place === "edges" ? 4 : 0
        Item {
            id: edge
            required property int index
            anchors.fill: parent
            readonly property var e: [
                { n: "top", f: Qt.point(0, 0), t: Qt.point(root.width, 0), v: Qt.point(0, 1), o: 0, s: root.width },
                { n: "right", f: Qt.point(root.width, 0), t: Qt.point(root.width, root.height), v: Qt.point(-1, 0), o: root.width, s: root.height },
                { n: "bottom", f: Qt.point(root.width, root.height), t: Qt.point(0, root.height), v: Qt.point(0, -1), o: root.width + root.height, s: root.width },
                { n: "left", f: Qt.point(0, root.height), t: Qt.point(0, 0), v: Qt.point(1, 0), o: 2 * root.width + root.height, s: root.height }][index]
            readonly property real depth: Math.max(14, root.height * 0.2)
            AmbientLight {
                anchors.fill: parent
                visible: !root.hx
                on: visible
                audio: stub; analyzer: demoAn; card: stub.card
                style: root.lineStyle; intensity: root.intensity; sensitivity: root.sensitivity; colors: root.colors
                track: "line"; reach: Math.max(12, root.height * 0.17)
                lineFrom: edge.e.f; lineTo: edge.e.t; inward: edge.e.v
                phaseOffset: edge.e.o / root.perimeter; phaseSpan: edge.e.s / root.perimeter
            }
            AmbientViz { // the strip as EdgeLightWindow sizes it, scaled to the preview
                visible: root.hx
                on: visible
                audio: stub; analyzer: demoAn; card: stub.card
                style: root.style; intensity: root.intensity; sensitivity: root.sensitivity; colors: root.colors
                edge: edge.e.n
                readonly property bool across: edge.e.n === "top" || edge.e.n === "bottom"
                width: across ? root.width : edge.depth
                height: across ? edge.depth : root.height
                x: edge.e.n === "right" ? root.width - width : 0
                y: edge.e.n === "bottom" ? root.height - height : 0
            }
        }
    }
    Item { // 下半屏 / 全屏: the area the layer-shell surface covers
        id: area
        visible: root.place === "lower" || root.place === "full"
        width: root.width
        height: root.place === "lower" ? root.height - Math.floor(root.height / 2) : root.height
        y: root.height - height
        AmbientViz {
            anchors.fill: parent
            visible: root.hx
            on: area.visible && root.hx
            audio: stub; analyzer: demoAn; card: stub.card
            style: root.style; intensity: root.intensity; sensitivity: root.sensitivity; colors: root.colors
            edge: "area"
        }
        AmbientLight {
            anchors.fill: parent
            visible: !root.hx
            on: area.visible && !root.hx
            audio: stub; analyzer: demoAn; card: stub.card
            style: root.lineStyle; intensity: root.intensity; sensitivity: root.sensitivity; colors: root.colors
            track: "line"; reach: height * 0.45
            lineFrom: Qt.point(width, height); lineTo: Qt.point(0, height); inward: Qt.point(0, -1)
        }
    }

    Shape { // the island itself, 岛仔's 经典黑 resident bar
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "#000000"; strokeColor: "transparent"
            PathPolyline {
                path: {
                    const b = root.box, p = DzShape.params(0, b.width, b.height, false)
                    return DzShape.outline(DzShape.sections(b.x, b.y, b.x + b.width, b.y + b.height, p.flare, p.flareH, p.radius))
                           .map(q => Qt.point(q.x, q.y))
                }
            }
        }
    }
}
