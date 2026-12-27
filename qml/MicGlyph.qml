// MicGlyph: Lucide "mic" (ISC), stroked like HxUi Icon; the bundled Lucide subset has no microphone.
//   MicGlyph { size: 16; color: "#ff5a5a" }
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property int size: 16
    property color color: "#ffffff"
    implicitWidth: size
    implicitHeight: size
    Shape {
        width: 24
        height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.color
            strokeWidth: 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: "M12 2a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V5a3 3 0 0 0-3-3Z M19 10v2a7 7 0 0 1-14 0v-2 M12 19v3" }
        }
    }
}
