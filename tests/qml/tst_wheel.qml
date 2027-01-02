// qmltestrunner -input tests/qml: the expanded island's wheel (#132). A list under the pointer scrolls and does not
// turn the page, at its edge the wheel turns one page only after a pause, outside any list it turns as before,
// touchpad inertia never turns and one touchpad gesture turns one page at most
import QtQuick
import QtTest
import "../../qml"
import "../../qml/dzwheel.js" as W

Item {
    id: view
    width: 420; height: 300
    property int turns: 0
    property int lastDir: 0
    Flickable { // a page list: 120 of content in an 80 tall view
        id: list
        y: 100; width: 420; height: 80
        contentHeight: 120
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        Rectangle { width: 420; height: 120; color: "gray" }
    }
    DzWheelPager { id: pager; onTurn: d => { view.turns++; view.lastDir = d } }

    TestCase {
        name: "Wheel"
        when: windowShown
        function init() { view.turns = 0; list.contentY = 0; list.cancelFlick(); pager.wheelState = W.fresh() }
        function settle() { tryVerify(() => !list.moving, 2000); wait(W.PAUSE + 60) }

        function test_outside_turns() {
            mouseWheel(view, 200, 30, 0, -120) // the header: no list
            compare(view.turns, 1); compare(view.lastDir, 1)
            wait(120)
            mouseWheel(view, 200, 250, 0, 120) // empty space below the list
            compare(view.turns, 2); compare(view.lastDir, -1)
        }
        function test_list_middle_scrolls() {
            list.contentY = 20 // mid list: 20 of 40
            mouseWheel(view, 200, 140, 0, -120)
            settle()
            verify(list.contentY > 20)
            compare(view.turns, 0)
        }
        function test_edge_turns_after_pause_only() {
            for (let i = 0; i < 6; ++i) { mouseWheel(view, 200, 140, 0, -120); wait(60) } // scroll onto the end
            tryVerify(() => list.atYEnd, 2000)
            compare(view.turns, 0) // the wheel that reached the end, and the ones right after it, do not turn
            settle()
            mouseWheel(view, 200, 140, 0, -120) // a further wheel after the pause: one page
            compare(view.turns, 1)
            mouseWheel(view, 200, 140, 0, -120) // not again without a new pause
            compare(view.turns, 1)
        }
        function test_no_pause_no_turn() {
            list.contentY = 40; settle() // already at the end
            W.decide(pager.wheelState, { now: 0, delta: -15, touchpad: false, phase: 0, over: null })
            for (let i = 0; i < 10; ++i) { mouseWheel(view, 200, 140, 0, -120); wait(100) } // a steady wheel, no rest
            verify(view.turns <= 1)
        }
        // the decision alone: touchpad phases
        function test_momentum_never_turns() {
            const s = W.fresh()
            let t = 0
            for (let i = 0; i < 20; ++i)
                compare(W.decide(s, { now: t += 16, delta: -3, touchpad: true, phase: 4, over: null }), 0)
        }
        function test_one_page_per_gesture() {
            const s = W.fresh()
            let t = 1000, n = 0
            n += Math.abs(W.decide(s, { now: t, delta: -2, touchpad: true, phase: 1, over: null }))
            for (let i = 0; i < 40; ++i)
                n += Math.abs(W.decide(s, { now: t += 16, delta: -4, touchpad: true, phase: 2, over: null }))
            compare(n, 1)
            n += Math.abs(W.decide(s, { now: t += 16, delta: -4, touchpad: true, phase: 1, over: null })) // new gesture
            n += Math.abs(W.decide(s, { now: t += 16, delta: -8, touchpad: true, phase: 2, over: null }))
            compare(n, 2)
        }
        function test_edge_of_moving_list_holds() {
            const s = W.fresh(), it = {}
            compare(W.decide(s, { now: 1000, delta: -15, touchpad: false, phase: 0, over: { item: it, y: 40, moving: true } }), 0)
            compare(W.decide(s, { now: 1200, delta: -15, touchpad: false, phase: 0, over: { item: it, y: 40, moving: false } }), 0)
            compare(W.decide(s, { now: 1600, delta: -15, touchpad: false, phase: 0, over: { item: it, y: 40, moving: false } }), 1)
        }
    }
}
