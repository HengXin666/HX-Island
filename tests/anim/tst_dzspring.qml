// qmltestrunner -input tests/anim/tst_dzspring.qml -import qml : DzSpring runs on real frames, follows 岛仔's
// anim.rs numbers (the open overshoot of OPEN_H, CLOSE without rebound), and stops its frame loop once settled
import QtQuick
import QtTest
import "../../qml"
import "../../qml/dzanim.js" as A

Item {
    id: top
    width: 100; height: 100
    DzSpring { id: openS; target: 30; stiffness: A.OPEN_H[0]; zeta: A.OPEN_H[1] }
    DzSpring { id: closeS; target: 232; stiffness: A.CLOSE[0]; zeta: A.CLOSE[1] }
    property bool open: false
    DzSpring { id: boundS; target: top.open ? 419 : 163; stiffness: A.OPEN_W[0]; zeta: A.OPEN_W[1] }
    TestCase {
        name: "DzSpring"
        when: windowShown
        function test_open_overshoots_then_rests() {
            compare(openS.pos, 30); verify(!openS.running)
            let peak = 0
            openS.target = 232
            verify(openS.running)
            for (let i = 0; i < 200 && openS.running; ++i) { wait(10); peak = Math.max(peak, openS.pos) }
            verify(peak > 232 && peak < 232 + 0.08 * 202, "OPEN_H overshoots a little: " + peak)
            tryVerify(() => !openS.running, 3000)
            compare(openS.pos, 232); compare(openS.vel, 0)
        }
        function test_close_never_rebounds() {
            closeS.target = 30
            let low = 1e9
            for (let i = 0; i < 200 && closeS.running; ++i) { wait(10); low = Math.min(low, closeS.pos) }
            tryVerify(() => !closeS.running, 3000)
            verify(low >= 30 - 1e-3, "CLOSE is critically damped: " + low)
            compare(closeS.pos, 30)
        }
        function test_bound_target_is_kept() { // the island binds its targets: a spring must never break them
            compare(boundS.pos, 163)
            open = true
            verify(boundS.running)
            tryVerify(() => !boundS.running, 3000)
            compare(boundS.pos, 419)
            open = false
            tryVerify(() => !boundS.running && boundS.pos === 163, 3000)
        }
        function test_matches_anim_rs_step() { // anim.rs tests::underdamped_spring_overshoots_then_settles
            const s = { pos: 0, vel: 0, target: 1, k: 320, c: A.damping(320, 0.7) }
            let peak = 0
            for (let i = 0; i < 120; ++i) { A.step(s, 1 / 60); peak = Math.max(peak, s.pos) }
            verify(peak > 1.02 && peak < 1.08, "peak " + peak)
            verify(A.settled(s.pos, s.vel, s.target, 1))
        }
    }
}
