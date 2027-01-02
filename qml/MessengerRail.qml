// MessengerRail: 岛仔's unread capsule beside the open island (daozai src/app.rs messenger_badge_rect /
// draw_unread_capsule), one logo per messenger INSTANCE (WeChat multi-open: WeChat ①, WeChat ②, then QQ), on the
// shared SideRail (the right side). A black pill UNREAD_W 40 wide, UNREAD_GAP 8 right of the open page and 8 below its
// top (the notch's screen edge), as tall as 4 + 36 per icon, or the page's height from three icons on (then
// (h - 4) / 3 a slot, the rest scroll under the wheel). Each icon at x 20 (QQ at 1.12), a red dot at (+10, -9) r 2.6
// while that instance has unread messages, and its account number in a light disc at (+10, +8.5) r 6 when the app
// runs more than once. It grows out of its own centre with appear and a click raises exactly that instance's window.
//   MessengerRail { instances: messengers.instances; pageH: 180; appear: 1; onActivate: id => messengers.activate(id) }
pragma ComponentBehavior: Bound
import QtQuick

SideRail {
    id: rail
    property var instances: []
    signal activateId(string id)
    model: instances
    fullW: 40
    slotH: 36
    maxSlots: 3
    onActivate: entry => rail.activateId(entry.id)

    // how many of this app the list holds: one account gets no number (unread_tag)
    function sameApp(app) { return instances.filter(i => i.app === app).length }

    delegate: Component {
        Item {
            id: cell
            readonly property var entry: parent ? parent.entry : null
            readonly property bool tagged: !!entry && rail.sameApp(entry.app) > 1
            // the badges sit on the side away from the island
            readonly property real side: rail.mirrored ? -1 : 1
            width: parent ? parent.width : 0
            height: parent ? parent.height : 0
            MessengerIcon { app: cell.entry ? cell.entry.app : ""; cx: 20; cy: cell.height / 2; k: cell.entry && cell.entry.app === "qq" ? 1.12 : 1 }
            Rectangle {
                objectName: "messengerDot"
                visible: !!cell.entry && !!cell.entry.unread
                x: 20 + 10 * cell.side - 2.6; y: cell.height / 2 - 9 - 2.6; width: 5.2; height: 5.2; radius: 2.6; antialiasing: true
                color: Qt.rgba(1, 72 / 255, 72 / 255, 1)
            }
            Rectangle {
                visible: cell.tagged
                x: 20 + 10 * cell.side - 6; y: cell.height / 2 + 8.5 - 6; width: 12; height: 12; radius: 6; antialiasing: true
                color: Qt.rgba(238 / 255, 238 / 255, 238 / 255, 1)
                Text {
                    anchors.centerIn: parent
                    text: cell.entry ? cell.entry.index : ""
                    color: Qt.rgba(28 / 255, 28 / 255, 28 / 255, 1)
                    font.family: Dz.kFONT; font.pointSize: 8.5 * 0.75; font.weight: Font.Bold
                }
            }
        }
    }
}
