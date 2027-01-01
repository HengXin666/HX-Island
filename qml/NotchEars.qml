// NotchEars: the two concave "ears" where the island meets the screen's top edge (刘海, after 岛仔's notch shape,
// daozai src/shape.rs): a fillet on each side of the shape's square top corners, so the island reads as hanging
// from the edge. Laid next to the shape: x is the shape's left edge, width its width.
//   NotchEars { x: shell.x; width: shell.width; size: 24; color: shell.fill }
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property real size: 24
    property color color: "#000000"
    height: size
    Repeater {
        model: [-1, 1]
        Shape {
            id: ear
            required property int modelData
            // the left ear spans [-size, 0], the right one [width, width + size]
            x: modelData < 0 ? -root.size : root.width
            width: root.size
            height: root.size
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: root.color
                strokeColor: "transparent"
                strokeWidth: 0
                // along the top edge to the shape's corner, down its side, then the concave curve back out
                startX: ear.modelData < 0 ? 0 : root.size
                startY: 0
                PathLine { x: ear.modelData < 0 ? root.size : 0; y: 0 }
                PathLine { x: ear.modelData < 0 ? root.size : 0; y: root.size }
                PathQuad {
                    x: ear.modelData < 0 ? 0 : root.size
                    y: 0
                    controlX: ear.modelData < 0 ? root.size : 0
                    controlY: 0
                }
            }
        }
    }
}
