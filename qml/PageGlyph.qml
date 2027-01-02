// PageGlyph: a page's icon as the page registry names it (island.js daozaiPages[].icon). "dz:<key>" draws 岛仔's own
// small monochrome page glyph (daozai src/paint.rs:689 page_shortcut_icon, stroke 1.15, around the centre of an 18×18
// box; the paths are qml/dzglyphs.js) as a vector Shape: a scale on it (the dock's fisheye) re-rasterises the curves
// on the GPU at the device pixel ratio, so the icon is sharp at any size and a colour change repaints nothing
// (no Canvas). Any other name is an HxUi icon.
//   PageGlyph { icon: "dz:music"; color: "#fff"; size: 18 }
import QtQuick
import QtQuick.Shapes
import HxUi

import "dzglyphs.js" as G

Item {
    id: g
    property string icon: ""
    property color color: "#aeaeae"
    property real size: G.BOX // the 18×18 box 岛仔 gives the glyph (daozai src/app.rs:6302)
    implicitWidth: size
    implicitHeight: size
    readonly property bool own: icon.indexOf("dz:") === 0
    readonly property string key: own ? icon.slice(3) : ""
    readonly property var paths: own ? G.glyph(key) : ({ thin: "", heavy: "", heavyW: 0, fill: "" })

    Icon { anchors.centerIn: parent; visible: !g.own && g.icon !== ""; name: g.own ? "" : g.icon; size: g.size * 0.78; color: g.color }
    Shape {
        visible: g.own
        width: G.BOX; height: G.BOX
        transformOrigin: Item.TopLeft
        scale: g.size / G.BOX
        preferredRendererType: Shape.CurveRenderer // analytic anti-aliasing, resolution independent
        ShapePath { // 岛仔's 1.15 line
            strokeColor: g.paths.thin !== "" ? g.color : "transparent"
            strokeWidth: G.STROKE
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap // egui strokes end flat (Shape::line / line_segment)
            joinStyle: ShapePath.MiterJoin
            PathSvg { path: g.paths.thin }
        }
        ShapePath { // the note's stems 1.6, the tray's bars 1.7
            strokeColor: g.paths.heavy !== "" ? g.color : "transparent"
            strokeWidth: g.paths.heavyW
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap
            joinStyle: ShapePath.MiterJoin
            PathSvg { path: g.paths.heavy }
        }
        ShapePath { // the note's heads and beam, the droplet, the calendar's days
            strokeColor: "transparent"
            strokeWidth: -1
            fillColor: g.paths.fill !== "" ? g.color : "transparent"
            PathSvg { path: g.paths.fill }
        }
    }
}
