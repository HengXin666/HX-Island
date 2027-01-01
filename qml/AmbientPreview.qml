// AmbientPreview: a small screen with the island at its top and the ambient light (AmbientLight) where the user put
// it: around the island, on all four screen edges, or along the bottom. The settings window's 氛围光 preview and the
// PR's frame strips; `audio` is the real AudioLevels while a song plays, else a DemoAudio.
//   AmbientPreview { audio: demo; card: demo.card; placement: "edges"; style: "ribbon"; colors: [...] }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import "dzshape.js" as DzShape

Item {
    id: root
    property var audio: null
    property var card: null
    property string placement: "island" // island | edges | bottom
    property string style: "halo"
    property real intensity: 0.7
    property var colors: ["#ff8a5c", "#8b6cff", "#3ad0ff"]
    property color wallpaper: "#2b3140"
    implicitWidth: 300
    implicitHeight: 172
    clip: true

    readonly property real islandW: Math.min(118, width * 0.39)
    readonly property real islandH: islandW * 26 / 118
    readonly property rect box: Qt.rect((width - islandW) / 2, 0, islandW, islandH)
    readonly property real perimeter: 2 * (width + height)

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
        visible: root.placement === "island"
        on: visible
        audio: root.audio; card: root.card; style: root.style; intensity: root.intensity; colors: root.colors
        track: "island"; islandBox: root.box; reach: Math.max(5, islandH * 0.42)
    }
    Repeater { // four edges, one ring
        model: root.placement === "edges" ? 4 : 0
        AmbientLight {
            required property int index
            anchors.fill: parent
            audio: root.audio; card: root.card; style: root.style; intensity: root.intensity; colors: root.colors
            track: "line"; reach: Math.max(12, root.height * 0.17)
            readonly property var e: [
                { f: Qt.point(0, 0), t: Qt.point(root.width, 0), n: Qt.point(0, 1), o: 0, s: root.width },
                { f: Qt.point(root.width, 0), t: Qt.point(root.width, root.height), n: Qt.point(-1, 0), o: root.width, s: root.height },
                { f: Qt.point(root.width, root.height), t: Qt.point(0, root.height), n: Qt.point(0, -1), o: root.width + root.height, s: root.width },
                { f: Qt.point(0, root.height), t: Qt.point(0, 0), n: Qt.point(1, 0), o: 2 * root.width + root.height, s: root.height }][index]
            lineFrom: e.f; lineTo: e.t; inward: e.n
            phaseOffset: e.o / root.perimeter; phaseSpan: e.s / root.perimeter
        }
    }
    AmbientLight { // the bottom strip
        anchors.fill: parent
        visible: root.placement === "bottom"
        on: visible
        audio: root.audio; card: root.card; style: root.style; intensity: root.intensity; colors: root.colors
        track: "line"; reach: Math.max(12, root.height * 0.17)
        lineFrom: Qt.point(root.width, root.height); lineTo: Qt.point(0, root.height); inward: Qt.point(0, -1)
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
