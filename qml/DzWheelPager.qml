// DzWheelPager: the expanded island's page wheel (#132). A list under the pointer scrolls first (Qt hands a
// Flickable the wheel before this handler); only at its edge and after a pause does the wheel turn a page, elsewhere it
// turns as 岛仔 does (daozai src/app.rs:3816-3870); touchpad inertia never turns and a touchpad gesture turns one
// page at most. The decision is qml/dzwheel.js.
//   DzWheelPager { enabled: root.multi; onTurn: d => root.step(d) }   // a child of the view; d: 1 on, -1 back
import QtQuick

import "dzwheel.js" as W

WheelHandler {
    id: pager
    objectName: "pageWheel"
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    property var wheelState: W.fresh()
    signal turn(int d)
    onWheel: event => {
        const view = pager.parent
        const f = view ? W.scrollableAt(view, event.x, event.y) : null
        const d = W.decide(wheelState, {
            now: Date.now(),
            delta: (event.angleDelta.y || event.angleDelta.x) / 8,
            touchpad: (!!event.device && event.device.type === PointerDevice.TouchPad)
                      || event.pixelDelta.x !== 0 || event.pixelDelta.y !== 0,
            phase: event.phase,
            over: f ? { item: f, y: f.contentY, moving: f.moving } : null
        })
        if (d !== 0)
            pager.turn(d)
        event.accepted = true
    }
}
