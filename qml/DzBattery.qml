// 岛仔 paint::battery(cx, cy, pct, charging, k) (daozai src/paint.rs:596-621): a ring r 8.2k, w 2.6k, the level as an
// arc from 12 o'clock, the percentage inside (5.8 at 100, else 6.6, scaled by k), a lightning glyph when the level is
// unknown. Used by the resident bar (k 1), the expanded top bar (k 0.8) and the pill → top bar morph between them.
// Fills its parent; cx/cy are in the parent's coordinates
import QtQuick
import QtQuick.Shapes

Item {
    id: bt
    property real cx: 0
    property real cy: 15
    property real k: 1
    property real pct: -1          // 0-100, < 0 unknown
    property bool charging: false
    anchors.fill: parent
    readonly property real level: pct >= 0 ? pct / 100 : 1
    readonly property color col: charging ? Qt.rgba(33 / 255, 235 / 255, 84 / 255, 1)
                               : level < 0.2 ? Qt.rgba(242 / 255, 48 / 255, 70 / 255, 1) : Qt.rgba(220 / 255, 220 / 255, 224 / 255, 1)
    readonly property real r: 8.2 * k
    readonly property real w: 2.6 * k
    readonly property real value: level >= 0.999 ? 1 : Math.max(0.02, level)
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath { // egui circle_stroke: the whole width outside the radius
            strokeColor: Qt.rgba(bt.col.r, bt.col.g, bt.col.b, 0.22); strokeWidth: bt.w; fillColor: "transparent"
            PathAngleArc { centerX: bt.cx; centerY: bt.cy; radiusX: bt.r + bt.w / 2; radiusY: radiusX; startAngle: 0; sweepAngle: 360 }
        }
        ShapePath { // the arc is centred on r; a full battery is the outside ring again
            strokeColor: bt.col; strokeWidth: bt.w; fillColor: "transparent"; capStyle: ShapePath.FlatCap
            PathAngleArc { centerX: bt.cx; centerY: bt.cy; radiusX: bt.value >= 0.999 ? bt.r + bt.w / 2 : bt.r; radiusY: radiusX; startAngle: -90; sweepAngle: 360 * Math.min(1, bt.value) }
        }
        ShapePath { // unknown level: the lightning glyph, two triangles (paint.rs:618-620)
            strokeColor: "transparent"; fillColor: bt.pct < 0 ? bt.col : "transparent"
            PathPolyline { path: [Qt.point(bt.cx + 1.6 * bt.k, bt.cy - 5.0 * bt.k), Qt.point(bt.cx - 3.2 * bt.k, bt.cy + 0.9 * bt.k), Qt.point(bt.cx + 0.3 * bt.k, bt.cy + 0.9 * bt.k)] }
        }
        ShapePath {
            strokeColor: "transparent"; fillColor: bt.pct < 0 ? bt.col : "transparent"
            PathPolyline { path: [Qt.point(bt.cx - 0.3 * bt.k, bt.cy - 0.9 * bt.k), Qt.point(bt.cx + 3.2 * bt.k, bt.cy - 0.9 * bt.k), Qt.point(bt.cx - 1.6 * bt.k, bt.cy + 5.0 * bt.k)] }
        }
    }
    Text {
        visible: bt.pct >= 0
        readonly property real sz: bt.pct >= 100 ? 5.8 : 6.6
        text: bt.pct >= 0 ? String(Math.round(bt.pct)) : ""
        color: bt.col
        font.family: Dz.kFONT; font.pointSize: Math.max(1, sz * bt.k * 0.75); font.weight: Font.Bold // px at the pinned 96 dpi (main.cpp)
        x: bt.cx - width / 2
        y: bt.cy + sz * 0.36 * bt.k - baselineOffset
    }
}
