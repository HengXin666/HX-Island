// PageGlyph: a page's icon as the page registry names it (island.js daozaiPages[].icon). "dz:<key>" draws 岛仔's own
// small monochrome page glyph (daozai src/paint.rs:689 page_shortcut_icon, stroke 1.15, in a 12×12 box around the
// centre); any other name is an HxUi icon.
//   PageGlyph { icon: "dz:music"; color: "#fff"; size: 18 }
import QtQuick
import HxUi

Item {
    id: g
    property string icon: ""
    property color color: "#aeaeae"
    property real size: 18 // the 18×18 box 岛仔 gives the glyph (daozai src/app.rs:6302)
    implicitWidth: size
    implicitHeight: size
    readonly property bool own: icon.indexOf("dz:") === 0
    readonly property string key: own ? icon.slice(3) : ""

    Icon { anchors.centerIn: parent; visible: !g.own && g.icon !== ""; name: g.own ? "" : g.icon; size: g.size * 0.78; color: g.color }
    Canvas {
        id: cv
        visible: g.own
        anchors.fill: parent
        renderTarget: Canvas.Image
        onPaint: {
            const c = getContext("2d")
            c.reset()
            const u = g.size / 18 // 岛仔 draws in an 18 px box
            c.translate(width / 2, height / 2)
            c.scale(u, u)
            c.strokeStyle = g.color; c.fillStyle = g.color
            c.lineWidth = 1.15; c.lineCap = "round"; c.lineJoin = "round"
            const line = (a, b) => { c.beginPath(); c.moveTo(a[0], a[1]); c.lineTo(b[0], b[1]); c.stroke() }
            const path = pts => { c.beginPath(); c.moveTo(pts[0][0], pts[0][1]); for (let i = 1; i < pts.length; ++i) c.lineTo(pts[i][0], pts[i][1]); c.stroke() }
            const outline = (x, y, w, h) => { c.beginPath(); c.roundedRect(x, y, w, h, 1, 1); c.stroke() }
            const ring = (x, y, r) => { c.beginPath(); c.arc(x, y, r, 0, 2 * Math.PI); c.stroke() }
            const dot = (x, y, r) => { c.beginPath(); c.arc(x, y, r, 0, 2 * Math.PI); c.fill() }
            switch (g.key) {
            case "music": { // note(0, 0, 12) daozai src/paint.rs:679
                const s = 12
                dot(-s * 0.24, s * 0.28, s * 0.14); dot(s * 0.26, s * 0.18, s * 0.14)
                c.lineWidth = 1.6
                line([-s * 0.11, s * 0.28], [-s * 0.11, -s * 0.30]); line([s * 0.39, s * 0.18], [s * 0.39, -s * 0.42])
                c.beginPath(); c.moveTo(-s * 0.11 - 0.8, -s * 0.30); c.lineTo(s * 0.39 + 0.8, -s * 0.42)
                c.lineTo(s * 0.39 + 0.8, -s * 0.30); c.lineTo(-s * 0.11 - 0.8, -s * 0.18); c.closePath(); c.fill()
                break }
            case "focus":
                ring(0, 1, 4.6); line([-1.8, -5.8], [1.8, -5.8]); line([0, -5.8], [0, -3.8]); path([[0, -1.5], [0, 1], [1.7, 2.1]])
                break
            case "health": { // droplet(0, 0, 11) daozai src/paint.rs:829
                const size = 11, r = size * 0.34, cy = size * 0.5 - r, ty = -size * 0.5, phi = Math.acos(Math.max(-1, Math.min(1, r / (cy - ty))))
                c.beginPath(); c.moveTo(0, ty)
                for (let i = 0; i <= 20; ++i) { const b = phi + (2 * Math.PI - 2 * phi) * i / 20; c.lineTo(r * Math.sin(b), cy - r * Math.cos(b)) }
                c.closePath(); c.fill()
                break }
            case "shelf":
                outline(-5.2, -1.8, 10.4, 6.7); outline(-6, -5, 12, 3.2); line([-1.4, 0.5], [1.4, 0.5])
                break
            case "tasks": // check(0, 0.2, 4, 1) daozai src/paint.rs:900
                outline(-4.4, -4.8, 8.8, 10); line([-1.8, -5.4], [1.8, -5.4])
                path([[-4 * 0.45, 0.2 + 4 * 0.02], [-4 * 0.12, 0.2 + 4 * 0.34], [4 * 0.48, 0.2 - 4 * 0.32]])
                break
            case "mail":
                outline(-6, -4.2, 12, 8.4); path([[-5.6, -3.5], [0, 0.8], [5.6, -3.5]])
                break
            case "quota":
                path([[0, -5.8], [1.6, -1.6], [5.8, 0], [1.6, 1.6], [0, 5.8], [-1.6, 1.6], [-5.8, 0], [-1.6, -1.6], [0, -5.8]])
                break
            case "calendar":
                outline(-5.2, -4.2, 10.4, 9.7); line([-5.2, -1.3], [5.2, -1.3]); line([-2.5, -5.5], [-2.5, -3]); line([2.5, -5.5], [2.5, -3])
                dot(-2.1, 1.6, 0.65); dot(0, 1.6, 0.65); dot(2.1, 1.6, 0.65)
                break
            case "weather":
                ring(0, 0, 2.8)
                for (let i = 0; i < 8; ++i) { const a = i * Math.PI / 4; line([Math.cos(a) * 4.4, Math.sin(a) * 4.4], [Math.cos(a) * 6, Math.sin(a) * 6]) }
                break
            case "performance":
                outline(-5.8, -4.6, 11.6, 9.2); path([[-4.1, 0.5], [-2.2, 0.5], [-1, -2.3], [1, 2.4], [2, 0.2], [4.1, 0.2]])
                break
            case "wireless":
                path([[0, -6], [4, -2.9], [-3.8, 3.2]]); path([[0, -6], [0, 6], [4, 2.9], [-3.8, -3.2]])
                break
            case "time-island":
                path([[-4.6, 1], [-4.6, -0.6], [-4.1, -2.6], [-2.8, -4.1], [-1.4, -4.8], [0, -5], [1.4, -4.8], [2.8, -4.1], [4.1, -2.6], [4.6, -0.6], [4.6, 1]])
                path([[0, -3], [0, -0.3], [1.9, -1.6]]); line([-6, 1.2], [6, 1.2]); line([-3.5, 3.4], [3.5, 3.4]); line([-1.4, 5.5], [1.4, 5.5])
                break
            case "tray": // a page 岛仔 has no glyph for: its three bars (daozai src/app.rs:6312)
                c.lineWidth = 1.7
                line([-5, 4], [-5, 1]); line([0, 4], [0, -4]); line([5, 4], [5, -1])
                break
            default:
                outline(-5.5, -4.5, 11, 9)
            }
        }
    }
    onColorChanged: cv.requestPaint()
    onKeyChanged: cv.requestPaint()
    onSizeChanged: cv.requestPaint()
}
