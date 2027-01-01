// SetResidentStrip: 常驻顺序: the collapsed island previewed on a rgb(19,25,36) stage (100 tall, radius 10) with its
// status items in their order; hold one and drag it left / right to move it. Items not shown now are dimmed to 0.38
// (daozai src/resident_settings.rs). Writes general.resident_order (item keys).
//   SetResidentStrip { order: [...]; active: { clock: true, ... }; onReordered: list => ... }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import HxUi

Rectangle {
    id: strip
    property var order: []
    property var active: ({})
    signal reordered(var list)
    implicitHeight: 100
    radius: 10
    color: "#131924"
    readonly property real itemW: 34
    // the clock and the focus countdown (focus_bar.rs FOCUS_WIDTH 68) are wider than an icon
    function cellW(k) { return k === "clock" || k === "focus" ? 74 : itemW }
    property int dragFrom: -1
    property real dragX: 0
    Rectangle { // the notch body: flat top, rounded bottom corners
        id: body
        width: strip.order.reduce((w, k) => w + strip.cellW(k), 0) + 24
        height: 30
        anchors.horizontalCenter: parent.horizontalCenter
        color: "#000000"
        radius: 12
        Rectangle { width: parent.width; height: 12; color: "#000000" }
    }
    Row {
        id: items
        anchors.horizontalCenter: body.horizontalCenter
        y: 1
        spacing: 0
        Repeater {
            model: strip.order
            Item {
                id: cell
                required property var modelData
                required property int index
                readonly property bool isClock: modelData === "clock"
                width: strip.cellW(modelData)
                height: 28
                opacity: strip.active[modelData] === false ? 0.38 : 1
                z: strip.dragFrom === index ? 2 : 1
                transform: Translate { x: strip.dragFrom === cell.index ? strip.dragX : 0 }
                Rectangle { anchors.fill: parent; radius: 6; color: Qt.rgba(1, 1, 1, 18 / 255); visible: hov.hovered && strip.dragFrom < 0 }
                // each item drawn the way the island draws it (岛仔 resident_settings.rs:146-171 draws the preview with the
                // bar's own painters): the real ResidentBar item where it needs no live data, 岛仔's placeholder where it
                // would (AI ring with "AI", partly-cloudy weather, the gauge, the Bluetooth mark). Replaces the Unicode
                // stand-ins (⚡ ▮▮ ◔ ᛒ) that meant nothing (#54 u1 audit)
                ResidentBar {
                    visible: ["battery", "clock", "music", "focus"].indexOf(cell.modelData) >= 0
                    anchors.centerIn: parent
                    width: implicitWidth
                    animate: false
                    battery: cell.modelData === "battery" ? { pct: -1, charging: false } : null // the settings window has no power reading
                    clock: cell.modelData === "clock" ? Qt.formatTime(new Date(), "hh:mm") : ""
                    music: cell.modelData === "music" ? { playing: false } : null
                    timer: cell.modelData === "focus" ? { left: 25 * 60, total: 25 * 60, rest: false } : null
                }
                Item { // QUOTA (no account): ring r 10 w 2 GRAY + "AI" 7 Bold (resident_settings.rs:171)
                    visible: cell.modelData === "quota"
                    anchors.centerIn: parent
                    width: 24; height: 24
                    Rectangle { anchors.centerIn: parent; width: 22; height: 22; radius: 11; color: "transparent"; border.width: 2; border.color: "#b2b2ba" }
                    Text { anchors.centerIn: parent; text: "AI"; color: "#ffffff"; font.pixelSize: 7; font.bold: true }
                }
                Icon { // WEATHER (no reading): the partly-cloudy icon 16 (resident_settings.rs:161)
                    visible: cell.modelData === "weather"
                    anchors.centerIn: parent
                    name: "cloud-sun"; size: 16; color: "#ffffff"
                }
                Shape { // PERFORMANCE (page off): arc r 7 from 2.25 to 7.18 rad w 2 GRAY + needle to (x+3, 11.5) (resident_settings.rs:152)
                    id: perf
                    visible: cell.modelData === "performance"
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    readonly property real cx: width / 2
                    readonly property real cy: height / 2
                    ShapePath {
                        strokeColor: "#b2b2ba"; strokeWidth: 2; fillColor: "transparent"
                        PathAngleArc { centerX: perf.cx; centerY: perf.cy; radiusX: 7; radiusY: 7; startAngle: 2.25 * 180 / Math.PI; sweepAngle: (7.18 - 2.25) * 180 / Math.PI }
                    }
                    ShapePath {
                        strokeColor: "#ffffff"; strokeWidth: 1.8; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                        startX: perf.cx; startY: perf.cy
                        PathLine { x: perf.cx + 3; y: perf.cy - 3.5 }
                    }
                }
                Image { // BLUETOOTH (no device): the Bluetooth mark (岛仔 device-icons/bluetooth-linear, resident_settings.rs:166)
                    visible: cell.modelData === "wireless"
                    anchors.centerIn: parent
                    source: "assets/device-icons/bluetooth-linear.png"
                    sourceSize: Qt.size(48, 48)
                    width: 14; height: 14; smooth: true; mipmap: true
                }
                HoverHandler { id: hov; cursorShape: strip.dragFrom === cell.index ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
                DragHandler {
                    target: null
                    yAxis.enabled: false
                    onActiveChanged: {
                        if (active) { strip.dragFrom = cell.index; strip.dragX = 0 }
                        else if (strip.dragFrom >= 0) {
                            const step = Math.round(strip.dragX / strip.itemW)
                            const to = Math.max(0, Math.min(strip.order.length - 1, strip.dragFrom + step))
                            if (to !== strip.dragFrom) {
                                const list = strip.order.slice()
                                const [it] = list.splice(strip.dragFrom, 1)
                                list.splice(to, 0, it)
                                strip.reordered(list)
                            }
                            strip.dragFrom = -1; strip.dragX = 0
                        }
                    }
                    onTranslationChanged: if (active) strip.dragX = translation.x
                }
            }
        }
    }
    SetText { anchors.horizontalCenter: parent.horizontalCenter; y: 78 - height / 2; px: 11; color: "#b4b4b4"; text: "按住组件左右拖动" }
}
