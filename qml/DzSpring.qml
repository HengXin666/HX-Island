// DzSpring: one of 岛仔's springs (daozai src/anim.rs Spring), integrated per rendered frame with the frame's own
// time, exactly as 岛仔 steps it (sub-steps <= 1/480 s, dt clamped to 0.1 s). It runs only while it is unsettled:
// a settled spring stops its FrameAnimation, so an idle island has no timer and draws nothing. The target may
// change at any time; the velocity is kept, so a close half way through an open bends round instead of jumping.
//   DzSpring { id: w; target: open ? 419 : 163; stiffness: open ? 330 : 620; zeta: open ? 0.70 : 1.0; scale: 419 }
//   width: w.pos
import QtQuick
import "dzanim.js" as A

FrameAnimation {
    id: root
    property real target: 0
    property real pos: 0            // starts on its target, at rest (anim.rs Spring::new)
    property real vel: 0
    property real stiffness: A.CLOSE[0]
    property real zeta: A.CLOSE[1]
    // settled(scale) of anim.rs:48 (within 0.2 % of scale, nearly still). 1 by default: the spring stops (and lands
    // on its target) only within 0.002 px at under 0.02 px/s, so its path is 岛仔's to the pixel until it rests
    property real scale: 1
    // 岛仔 snaps a closing shape that crosses its rest size from outside (app.rs:5525-5528): NaN turns it off
    property real floor: NaN
    property bool enabled: true
    readonly property bool settled: A.settled(pos, vel, target, scale)
    signal stepped(real dt)

    // anim.rs:30 snap; target is the caller's binding here, so only the state is reset (assigning it would break it)
    function snap(v) { vel = 0; pos = v }
    running: enabled && !settled
    Component.onCompleted: snap(target)
    onEnabledChanged: if (!enabled) snap(target)
    onTargetChanged: if (!enabled) snap(target) // reduced motion: land at once
    onTriggered: {
        const s = { pos: pos, vel: vel, target: target, k: stiffness, c: A.damping(stiffness, zeta) }
        const prev = s.pos
        A.step(s, frameTime)
        if (!isNaN(floor) && prev >= floor && s.pos < floor) { s.pos = floor; s.vel = 0 }
        // at rest: land on the target itself, so a settled island sits on whole pixels
        if (A.settled(s.pos, s.vel, target, scale)) { s.pos = target; s.vel = 0 }
        vel = s.vel
        pos = s.pos
        stepped(frameTime)
    }
}
