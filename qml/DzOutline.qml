// DzOutline: the island's silhouette drawn the way 岛仔 draws it, as ONE closed outline (dzshape.js, a port of
// daozai src/shape.rs): the 刘海 shoulders flaring out of the screen's top edge, the walls and the round bottom
// corners are a single antialiased polygon, so there is no seam where the shoulder meets the body. Shoulder width,
// shoulder height and corner radius follow the open progress continuously (daozai src/app.rs:4056-4066), in every
// state (the resident bar, a live activity, the drop target, expanding, collapsing). Behind it the drop shadow
// 岛仔 fades in as it opens (src/shape.rs shadow(): four grown copies, each fading out, top edge never feathered).
// The 胶囊 (pill, off the top edge) is 岛仔's rounded rectangle with its pill_shadow instead.
//   DzOutline { anchors.fill: parent; shapeX: shell.x; shapeY: shell.y; shapeW: shell.width; shapeH: shell.height
//               restH: 30; pageH: 180; pill: false; fill: "#000000" }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import HxIsland.Dz
import "dzshape.js" as DzShape

Item {
    id: root
    // the body's box in this item's coordinates (its top edge is the screen's top edge for the 刘海)
    property real shapeX: 0
    property real shapeY: 0
    property real shapeW: DzShape.BAR_H * 4
    property real shapeH: DzShape.BAR_H
    property real restH: DzShape.BAR_H  // the collapsed height the progress counts from
    property real pageH: DzShape.PH     // the open page's height (progress 1)
    property real pageW: DzShape.PW
    property bool pill: false           // 胶囊 (off the top edge): no shoulders, capsule radius
    property color fill: "#000000"
    property bool shadow: true
    // one physical pixel: 岛仔's feather is 1 / pixels_per_point
    readonly property real feather: 1 / Math.max(1, Screen.devicePixelRatio)

    readonly property real progress: DzShape.progress(shapeH, restH, pageH)
    readonly property var params: DzShape.params(progress, shapeW, shapeH, pill, pageW)
    function polyline(pts) {
        const out = new Array(pts.length)
        for (let i = 0; i < pts.length; ++i)
            out[i] = Qt.point(pts[i].x, pts[i].y)
        return out
    }
    readonly property var shadowLayers: shadow ? DzShape.shadow(shapeX, shapeY, shapeW, shapeH, params, progress, 24, pill, feather) : []
    // GPU backends: the outlines go to one pre-tessellated mesh (DzMesh, src/ui/dz_mesh.cpp) built on the render thread's
    // sync. The Shapes below stay for the software renderer (it draws no custom geometry) and for
    // HX_ISLAND_SHAPE_SHADOW=1 (A/B): as CurveRenderer paths they were re-processed on the GUI thread every frame of a
    // morph, 39 of them at 2x, which held the springs (FrameAnimation, GUI thread) to ~20 fps (#54, f1)
    readonly property bool meshed: mesh.available && GraphicsInfo.api !== GraphicsInfo.Software
    readonly property var rawBody: DzShape.body(shapeX, shapeY, shapeW, shapeH, params, feather, pill)
    readonly property var bodyPoints: meshed ? [] : polyline(rawBody)
    // the body is opaque and drawn over the shadow in the same mesh, so the mesh needs no hole
    readonly property var shadowHole: !meshed && shadowLayers.length > 0 ? DzShape.shadowHole(shapeX, shapeY, shapeW, shapeH, params, feather, pill) : null
    readonly property var holePoints: shadowHole ? polyline(shadowHole) : []

    // the shadow's nested fills (one per physical pixel of each fade), outermost first. The layers exist from the
    // start (a fixed count), hidden while the island is at rest, so opening only changes their paths (#133)
    Repeater {
        model: root.shadow && !root.meshed ? DzShape.shadowCount(24, root.pill, root.feather) : 0
        Shape {
            id: layer
            required property int index
            readonly property var entry: index < root.shadowLayers.length ? root.shadowLayers[index] : null
            anchors.fill: parent
            visible: !!entry
            antialiasing: true
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillColor: layer.entry ? Qt.rgba(0, 0, 0, layer.entry.alpha) : "transparent"
                // a band from the fill's outline in to just inside the body (solid when there is no hole)
                PathMultiline {
                    paths: !layer.entry ? [] : root.holePoints.length > 0 ? [root.polyline(layer.entry.points), root.holePoints]
                                                                         : [root.polyline(layer.entry.points)]
                }
            }
        }
    }
    DzMesh {
        id: mesh
        objectName: "dzOutlineMesh"
        anchors.fill: parent
        visible: root.meshed
        layers: root.meshed ? root.shadowLayers : []
        body: root.meshed ? root.rawBody : []
        fill: root.fill
        feather: root.feather
    }
    Shape {
        objectName: "dzOutlineBody"
        visible: !root.meshed
        anchors.fill: parent
        antialiasing: true
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillColor: root.fill
            PathPolyline { path: root.bodyPoints }
        }
    }
}
