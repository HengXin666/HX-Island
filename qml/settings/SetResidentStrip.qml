// SetResidentStrip: 常驻顺序: the collapsed island previewed on a rgb(19,25,36) stage (100 tall, radius 10) with its
// status items in their order; hold one and drag it left / right to move it. Items not shown now are dimmed to 0.38
// (daozai src/resident_settings.rs). Writes general.resident_order (item keys).
//   SetResidentStrip { order: [...]; active: { clock: true, ... }; onReordered: list => ... }
pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: strip
    property var order: []
    property var active: ({})
    signal reordered(var list)
    implicitHeight: 100
    radius: 10
    color: "#131924"
    readonly property real itemW: 34
    property int dragFrom: -1
    property real dragX: 0
    Rectangle { // the notch body: flat top, rounded bottom corners
        id: body
        width: strip.order.length * strip.itemW + 40 + 24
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
                width: isClock ? 74 : strip.itemW
                height: 28
                opacity: strip.active[modelData] === false ? 0.38 : 1
                z: strip.dragFrom === index ? 2 : 1
                transform: Translate { x: strip.dragFrom === cell.index ? strip.dragX : 0 }
                Rectangle { anchors.fill: parent; radius: 6; color: Qt.rgba(1, 1, 1, 18 / 255); visible: hov.hovered && strip.dragFrom < 0 }
                Text {
                    anchors.centerIn: parent
                    text: ({ "clock": "07:40", "battery": "⚡", "music": "▮▮", "weather": "☀", "quota": "AI", "focus": "25:00",
                             "performance": "◔", "wireless": "ᛒ", "pet": "▮▮", "date": "1月1日" })[cell.modelData] || "•"
                    color: cell.modelData === "focus" ? "#c0392b" : cell.modelData === "weather" ? "#f5c04a" : cell.modelData === "clock" ? "#ffffff" : "#b4b4b4"
                    font.pixelSize: cell.isClock ? 15 : cell.modelData === "focus" || cell.modelData === "quota" ? 9 : 12
                    font.weight: cell.isClock ? Font.Bold : Font.Normal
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
