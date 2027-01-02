// SideRail: a rounded vertical pill docked beside the open island, one slot per entry of `model`, on either side:
// the right one lists the message apps (MessengerRail), the left one the running windows or the data widgets the
// user picked (LeftRail, 设置 › 外观 › 左侧栏). 岛仔's unread capsule (daozai src/app.rs messenger_badge_rect /
// draw_unread_capsule) generalised: fullW wide, 4 + slotH per entry, or the page's height from maxSlots entries on
// (then (h - 4) / maxSlots a slot, the rest scroll under the wheel with a faint bar at each clipped edge). It grows
// out of its own centre with appear (the island's spring drives it through the open progress), a hover disc shows
// under the pointer, a click emits activate(entry). mirrored: the rail is on the island's left, so a delegate puts
// its badges and markers on the outer (left) side. The black body and its shadow are the island's (IslandSurface
// RailBody, DzOutline on the GPU path), drawn under this item.
//   SideRail { mirrored: true; model: windows.windows; delegate: Component { ... parent.entry ... } }
// A delegate is loaded into each slot; it reads parent.entry (the model entry), parent.index, parent.hovered and
// its size from parent (fullW x slot).
pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: rail
    property bool mirrored: false
    property var model: []
    property Component delegate: null
    property real pageH: 140   // the open page's height (page_height), the rail's full height from maxSlots on
    property real appear: 1
    property real fullW: 40
    property real slotH: 36
    property int maxSlots: 3
    property real hoverW: 32   // the hover disc (a rounded square when wider than the slot is tall)
    property bool clickable: true
    signal activate(var entry)

    readonly property int n: model ? model.length : 0
    readonly property real gap: 8
    readonly property real fullH: n >= maxSlots ? pageH - gap : 4 + slotH * n
    readonly property real slot: n >= maxSlots ? (fullH - 4) / maxSlots : slotH
    readonly property real maxScroll: Math.max(0, n - maxSlots) * slot
    property real scroll: 0
    onMaxScrollChanged: scroll = Math.max(0, Math.min(scroll, maxScroll))
    width: fullW
    height: fullH

    Item {
        id: content
        objectName: "sideRailContent"
        width: rail.fullW
        height: rail.fullH
        x: (rail.width - width * rail.appear) / 2
        y: (rail.height - height * rail.appear) / 2
        scale: rail.appear
        transformOrigin: Item.TopLeft
        opacity: rail.appear
        Item {
            id: inner
            y: 2
            width: parent.width
            height: parent.height - 4
            clip: true
            Repeater {
                model: rail.model
                Item {
                    id: cell
                    required property var modelData
                    required property int index
                    readonly property real cy: rail.slot * (index + 0.5) - rail.scroll // 2 + slot (i + .5) in the capsule
                    y: cy - rail.slot / 2
                    width: inner.width
                    height: rail.slot
                    visible: cy > -rail.slot && cy < inner.height + rail.slot
                    Rectangle { // hover
                        anchors.centerIn: parent
                        width: rail.hoverW; height: Math.min(32, cell.height - 2); radius: Math.min(width, height) / 2
                        color: Qt.rgba(1, 1, 1, area.pressed ? 0.16 : 0.1)
                        opacity: rail.clickable && area.containsMouse ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: 120 } }
                    }
                    Loader {
                        id: slotLoader
                        readonly property var entry: cell.modelData
                        readonly property int index: cell.index
                        readonly property bool hovered: area.containsMouse
                        readonly property bool mirrored: rail.mirrored
                        width: cell.width
                        height: cell.height
                        sourceComponent: rail.delegate
                    }
                    MouseArea {
                        id: area
                        objectName: "sideRailSlot_" + (cell.modelData && cell.modelData.id !== undefined ? cell.modelData.id : cell.index)
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: rail.clickable
                        cursorShape: Qt.PointingHandCursor
                        onClicked: rail.activate(cell.modelData)
                    }
                }
            }
        }
        // more entries than fit: a faint line at each clipped edge
        Rectangle { visible: rail.maxScroll > 0 && rail.scroll > 0.5; x: (parent.width - 12) / 2; y: 4; width: 12; height: 2; radius: 1; color: Qt.rgba(1, 1, 1, 0.35) }
        Rectangle { visible: rail.maxScroll > 0 && rail.scroll < rail.maxScroll - 0.5; x: (parent.width - 12) / 2; y: parent.height - 6; width: 12; height: 2; radius: 1; color: Qt.rgba(1, 1, 1, 0.35) }
        WheelHandler {
            enabled: rail.maxScroll > 0
            onWheel: event => rail.scroll = Math.max(0, Math.min(rail.maxScroll, rail.scroll - event.angleDelta.y / 120 * 25))
        }
    }
}
