// MessengerRail: 岛仔's unread capsule beside the open island (daozai src/app.rs messenger_badge_rect /
// draw_unread_capsule), one logo per messenger INSTANCE (WeChat multi-open: WeChat ①, WeChat ②, then QQ). A black
// pill UNREAD_W 40 wide, UNREAD_GAP 8 right of the open page and 8 below its top (the notch's screen edge), as tall as
// 4 + 36 per icon, or the page's height from three icons on (then (h - 4) / 3 a slot, the rest scroll under the wheel
// with a faint bar at the clipped edge). Each icon at x 20 (QQ at 1.12), a red dot at (+10, -9) r 2.6 while that
// instance has unread messages, and its account number in a light disc at (+10, +8.5) r 6 when the app runs more
// than once. It grows out of its own centre with appear (1 while open, from .7 of the open progress) and a click
// raises exactly that instance's window.
//   MessengerRail { instances: messengers.instances; pageH: 180; appear: 1; onActivate: id => messengers.activate(id) }
pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: rail
    property var instances: []
    property real pageH: 140   // the open page's height (page_height), the rail's full height from three icons on
    property real appear: 1
    signal activate(string id)

    readonly property int n: instances.length
    readonly property real gap: 8
    readonly property real fullW: 40
    readonly property real fullH: n >= 3 ? pageH - gap : 4 + 36 * n
    readonly property real slot: n >= 3 ? (fullH - 4) / 3 : 36
    readonly property real maxScroll: Math.max(0, n - 3) * slot
    property real scroll: 0
    onMaxScrollChanged: scroll = Math.max(0, Math.min(scroll, maxScroll))

    // how many of this app the list holds: one account gets no number (unread_tag)
    function sameApp(app) { return instances.filter(i => i.app === app).length }

    Item {
        id: content
        objectName: "messengerRailContent"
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
                model: rail.instances
                Item {
                    id: cell
                    required property var modelData
                    required property int index
                    readonly property real cy: rail.slot * (index + 0.5) - rail.scroll // 2 + slot (i + .5) in the capsule
                    readonly property bool tagged: rail.sameApp(modelData.app) > 1
                    y: cy - rail.slot / 2
                    width: inner.width
                    height: rail.slot
                    visible: cy > -rail.slot && cy < inner.height + rail.slot
                    Rectangle { // hover
                        anchors.centerIn: parent
                        width: 32; height: 32; radius: 16
                        color: Qt.rgba(1, 1, 1, area.pressed ? 0.16 : 0.1)
                        opacity: area.containsMouse ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: 120 } }
                    }
                    MessengerIcon { app: cell.modelData.app; icon: cell.modelData.icon ?? ""; cx: 20; cy: cell.height / 2; k: cell.modelData.app === "qq" ? 1.12 : 1 }
                    Rectangle { // unread: 岛仔's red dot; with a known count (notifications) a red pill with the number
                        objectName: "messengerDot"
                        readonly property int n: cell.modelData.count ?? -1
                        readonly property bool counted: n > 0
                        visible: !!cell.modelData.unread
                        x: counted ? 30 - width / 2 : 30 - 2.6
                        y: counted ? cell.height / 2 - 9 - 6 : cell.height / 2 - 9 - 2.6
                        width: counted ? Math.max(12, countText.implicitWidth + 6) : 5.2
                        height: counted ? 12 : 5.2
                        radius: height / 2; antialiasing: true
                        color: Qt.rgba(1, 72 / 255, 72 / 255, 1)
                        Text {
                            id: countText
                            objectName: "messengerCount"
                            visible: parent.counted
                            anchors.centerIn: parent
                            text: parent.n > 99 ? "99+" : parent.n
                            color: "white"
                            font.family: Dz.kFONT; font.pointSize: 8.5 * 0.75; font.weight: Font.Bold
                        }
                    }
                    Rectangle {
                        visible: cell.tagged
                        x: 30 - 6; y: cell.height / 2 + 8.5 - 6; width: 12; height: 12; radius: 6; antialiasing: true
                        color: Qt.rgba(238 / 255, 238 / 255, 238 / 255, 1)
                        Text {
                            anchors.centerIn: parent
                            text: cell.modelData.index
                            color: Qt.rgba(28 / 255, 28 / 255, 28 / 255, 1)
                            font.family: Dz.kFONT; font.pointSize: 8.5 * 0.75; font.weight: Font.Bold
                        }
                    }
                    MouseArea {
                        id: area
                        objectName: "messengerRail_" + cell.modelData.id
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: rail.activate(cell.modelData.id)
                    }
                }
            }
        }
        // more icons than fit: a faint line at each clipped edge
        Rectangle { visible: rail.maxScroll > 0 && rail.scroll > 0.5; x: 14; y: 4; width: 12; height: 2; radius: 1; color: Qt.rgba(1, 1, 1, 0.35) }
        Rectangle { visible: rail.maxScroll > 0 && rail.scroll < rail.maxScroll - 0.5; x: 14; y: parent.height - 6; width: 12; height: 2; radius: 1; color: Qt.rgba(1, 1, 1, 0.35) }
        WheelHandler {
            enabled: rail.maxScroll > 0
            onWheel: event => rail.scroll = Math.max(0, Math.min(rail.maxScroll, rail.scroll - event.angleDelta.y / 120 * 25))
        }
    }
}
