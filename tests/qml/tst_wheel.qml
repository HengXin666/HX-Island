// qmltestrunner -input tests/qml: the expanded island's wheel (#132). A list under the pointer scrolls and does not
// turn the page, at its edge the wheel turns one page only after a pause, outside any list it turns as before,
// touchpad inertia never turns and one touchpad gesture turns one page at most; the todo rows and the wireless
// device pages are such lists too. Run with -import tests/qml/stubs (HxUi)
import QtQuick
import QtTest
import "../../qml"
import "../../qml/pages"
import "../../qml/dzwheel.js" as W

Item {
    width: 860; height: 520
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

    // the real pages, each in a frame with its own pager as ExpandedView has it
    Item {
        id: todoFrame
        x: 430; width: 419; height: 140
        property int turns: 0
        TodoPage { id: todo; card: cards.todo(6) }
        DzWheelPager { id: todoPager; onTurn: todoFrame.turns++ }
    }
    Item {
        id: wirelessFrame
        y: 310; width: 419; height: 194
        property int turns: 0
        WirelessPage { id: wireless; card: cards.wireless(9) }
        DzWheelPager { id: wirelessPager; onTurn: wirelessFrame.turns++ }
    }
    QtObject {
        id: cards
        function todo(n) {
            const items = []
            for (let i = 0; i < n; ++i)
                items.push({ kind: "todo", id: "t" + i, title: "item " + i, done: false, action: "done:t" + i })
            return { id: "agenda", detail: { items: items } }
        }
        function wireless(n) {
            const devices = []
            for (let i = 0; i < n; ++i)
                devices.push({ id: "d" + i, name: "dev " + i, battery: 50 + i, kind: "mouse" })
            return { detail: { devices: devices } }
        }
    }

    TestCase {
        name: "PageWheel"
        when: windowShown
        readonly property var todoList: findChild(todo, "todoList")
        readonly property var deck: findChild(wireless, "wirelessDeck")
        function init() {
            wireless.focusId = ""
            todo.card = cards.todo(6); wireless.card = cards.wireless(9)
            todoFrame.turns = 0; wirelessFrame.turns = 0
            todoList.contentY = 0; deck.contentY = 0
            todoPager.wheelState = W.fresh(); wirelessPager.wheelState = W.fresh()
        }
        function rest(list) { tryVerify(() => !list.moving && !list.flicking, 2000); wait(W.PAUSE + 250) }

        function test_todo_rows_are_a_list() {
            verify(todoList)
            compare(W.scrollableAt(todoFrame, 287, 60), todoList) // the list card
            compare(W.scrollableAt(todoFrame, 60, 60), null)      // the count on the left
        }
        function test_todo_wheel_scrolls_rows_not_pages() {
            mouseWheel(todoFrame, 287, 60, 0, -120)
            rest(todoList)
            verify(todoList.contentY > 0)
            compare(todoFrame.turns, 0)
            const row = todoList.contentY / 22 // it rests on a row
            compare(Math.abs(row - Math.round(row)) < 0.01, true)
        }
        function test_todo_end_turns_after_pause() {
            for (let i = 0; i < 6; ++i) { mouseWheel(todoFrame, 287, 60, 0, -120); wait(60) }
            rest(todoList)
            verify(todoList.atYEnd)
            compare(todoFrame.turns, 0)
            mouseWheel(todoFrame, 287, 60, 0, -120)
            compare(todoFrame.turns, 1)
        }
        function test_todo_outside_list_turns() {
            mouseWheel(todoFrame, 60, 60, 0, -120)
            compare(todoFrame.turns, 1)
        }
        function test_todo_short_list_turns() {
            todo.card = cards.todo(3) // fits: nothing to scroll
            wait(50)
            compare(W.scrollableAt(todoFrame, 287, 60), null)
            mouseWheel(todoFrame, 287, 60, 0, -120)
            compare(todoFrame.turns, 1)
        }

        function test_wireless_pages_are_a_list() {
            verify(deck)
            compare(W.scrollableAt(wirelessFrame, 150, 90), deck)
            compare(wireless.pages, 3)
        }
        function test_wireless_wheel_steps_device_pages() {
            mouseWheel(wirelessFrame, 150, 90, 0, -120)
            rest(deck)
            compare(wireless.pageAt, 1)
            compare(deck.contentY, 194) // a whole page of devices
            compare(wirelessFrame.turns, 0)
            mouseWheel(wirelessFrame, 150, 90, 0, 120)
            rest(deck)
            compare(wireless.pageAt, 0)
            compare(wirelessFrame.turns, 0)
        }
        function test_wireless_last_page_turns_after_pause() {
            for (let i = 0; i < 2; ++i) { mouseWheel(wirelessFrame, 150, 90, 0, -120); rest(deck) }
            compare(wireless.pageAt, 2)
            compare(wirelessFrame.turns, 0)
            mouseWheel(wirelessFrame, 150, 90, 0, -120)
            compare(wirelessFrame.turns, 1)
        }
        function test_wireless_one_page_turns() {
            wireless.card = cards.wireless(3)
            wait(50)
            compare(W.scrollableAt(wirelessFrame, 150, 90), null)
            mouseWheel(wirelessFrame, 150, 90, 0, -120)
            compare(wirelessFrame.turns, 1)
        }
        function test_wireless_pager_arrows_follow_list() {
            mouseClick(wirelessFrame, 348, 179) // › over the last column: the arrow only
            rest(deck)
            compare(wireless.pageAt, 1)
            compare(wireless.focusId, "")
            mouseClick(wirelessFrame, 296, 179) // ‹
            rest(deck)
            compare(wireless.pageAt, 0)
            compare(wireless.focusId, "")
        }
        function test_snap_target() {
            compare(W.snapTarget(72, 0, 194, 388), 194)
            compare(W.snapTarget(316, 388, 194, 388), 194)
            compare(W.snapTarget(100, 100, 22, 88), 88) // at rest: the nearest row
            compare(W.snapTarget(45, 44, 22, 88), 66)   // moved on: the next row
            compare(W.snapTarget(500, 0, 194, 388), 388)
        }
    }
}
