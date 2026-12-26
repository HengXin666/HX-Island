// ProgressRing: a small determinate ring (compact island trailing element for a backup or a download).
//   ProgressRing { value: card.progress; size: 18; color: Theme.brand }
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property real value: 0
    property int size: 18
    property real thickness: 2.5
    property color color: "#ffffff"
    property color trackColor: Qt.rgba(1, 1, 1, 0.2)
    implicitWidth: size
    implicitHeight: size

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.trackColor
            strokeWidth: root.thickness
            fillColor: "transparent"
            PathAngleArc {
                centerX: root.size / 2; centerY: root.size / 2
                radiusX: (root.size - root.thickness) / 2; radiusY: radiusX
                startAngle: 0; sweepAngle: 360
            }
        }
        ShapePath {
            strokeColor: root.color
            strokeWidth: root.thickness
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: root.size / 2; centerY: root.size / 2
                radiusX: (root.size - root.thickness) / 2; radiusY: radiusX
                startAngle: -90; sweepAngle: 360 * Math.max(0, Math.min(1, root.value))
            }
        }
    }
}
