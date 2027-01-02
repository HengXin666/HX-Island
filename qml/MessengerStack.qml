// MessengerStack: 岛仔's collapsed unread entry (daozai src/app.rs draw_unread_stack): one logo per app with unread
// messages (several WeChat accounts share one), side by side at x 16 + 22k on the 30 px bar's y 14, WeChat at .85 and
// QQ at .92 (Adapter collapsed_icon_scale), each with a small red dot (x + 8, y - 7, r 2.6, rgb 255 59 48) and no
// number. It joins the island's body on its right (bar_parts: body = panel ∪ badge). One unread instance: a click
// raises it; several: a click opens the island to choose (reveal_unread).
//   MessengerStack { instances: messengers.instances; onActivate: id => ...; onReveal: ... }
pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: stack
    property var instances: []
    signal activate(string id)
    signal reveal()
    readonly property var unread: instances.filter(i => i && i.unread)
    readonly property var apps: {
        const out = []
        for (const i of unread)
            if (out.indexOf(i.app) < 0)
                out.push(i.app)
        return out
    }
    implicitWidth: apps.length ? 32 + 22 * (apps.length - 1) : 0 // unread_stack_len, unread_step 22
    implicitHeight: 30

    Repeater {
        model: stack.apps
        Item {
            id: slot
            required property string modelData
            required property int index
            readonly property real x0: 16 + 22 * index
            MessengerIcon { app: slot.modelData; icon: stack.unread.find(i => i.app === slot.modelData)?.icon ?? ""; cx: slot.x0; cy: 14; k: slot.modelData === "qq" ? 0.92 : 0.85 }
            Rectangle { x: slot.x0 + 8 - 2.6; y: 14 - 7 - 2.6; width: 5.2; height: 5.2; radius: 2.6; antialiasing: true; color: Qt.rgba(1, 59 / 255, 48 / 255, 1) }
        }
    }
    MouseArea {
        anchors.fill: parent
        enabled: stack.unread.length > 0
        cursorShape: Qt.PointingHandCursor
        onClicked: stack.unread.length === 1 ? stack.activate(stack.unread[0].id) : stack.reveal()
    }
}
