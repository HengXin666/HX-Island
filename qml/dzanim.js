.pragma library
// 岛仔's motion, copied 1:1 (Renly1994/xiaotang-daozai, MIT): daozai src/anim.rs (Spring, smoothstep) and the
// motion constants of daozai src/app.rs. Every open / close / resize / page turn of the island runs on these
// numbers. DzSpring.qml integrates a spring per frame with step(); the proof harness (tests/anim/) runs this
// very file next to 岛仔's Rust to overlay the curves.

// ---- constants (stiffness k, damping ratio zeta) ----
var OPEN_W = [330.0, 0.70]          // daozai src/app.rs:116 展开宽: 欠阻尼, ~5% 过冲
var OPEN_H = [290.0, 0.74]          // daozai src/app.rs:117 展开高: 略软, 像垂落
var CLOSE = [620.0, 1.0]            // daozai src/app.rs:119 收起: 临界阻尼, ~0.18 s 无回弹
var SWELL = [1.075, 1.13]           // daozai src/app.rs:114 悬停微胀 (宽, 高)
var SWELL_K = [420.0, 0.8]          // daozai src/app.rs:123
var LEAVE_DELAY = 0.12              // daozai src/app.rs:112 移开后多久开始收起 (s)
var PAGE_SLIDE = 32.0               // daozai src/app.rs:124
var PAGE_TURN_DURATION = 0.34       // daozai src/app.rs:125 (s)
var LIFT_K = [420.0, 0.38]          // daozai src/app.rs:902 拿起/放下
var STRETCH_K = [260.0, 0.6]        // daozai src/app.rs:1385 drag_stretch
var STRETCH_MAX = 0.22              // daozai src/app.rs:909
var STRETCH_SPEED = 1400.0          // daozai src/app.rs:910

// daozai src/model.rs:1029 hover_delay / :1039 motion_rate, by 展开速度 (general.expand_speed fast|normal|calm)
function motionRate(speed) { return speed === "fast" ? 1.4 : speed === "calm" ? 0.70 : 1.0 }
function hoverDelay(speed, minimal) {
    if (speed === "fast") return 0.0
    if (speed === "calm") return minimal ? 0.75 : 0.45
    return minimal ? 0.40 : 0.20
}

// ---- Spring: x'' = -k(x - target) - c x', semi-implicit Euler, sub-steps <= 1/480 s (daozai src/anim.rs:6-51) ----
function damping(stiffness, zeta) { return 2.0 * zeta * Math.sqrt(stiffness) } // anim.rs:26 tune
// one frame of dt seconds on s = {pos, vel, target, k, c}; mutates s
function step(s, dt) {
    dt = Math.min(Math.max(dt, 0.0), 0.1)             // anim.rs:37 掉帧限幅
    var n = Math.max(Math.ceil(dt * 480.0), 1.0)      // anim.rs:38
    var h = dt / n
    for (var i = 0; i < n; ++i) {
        var a = -s.k * (s.pos - s.target) - s.c * s.vel
        s.vel += a * h
        s.pos += s.vel * h
    }
}
function settled(pos, vel, target, scale) {        // anim.rs:48
    return Math.abs(pos - target) < 0.002 * scale && Math.abs(vel) < 0.02 * scale
}

// ---- easing (daozai src/anim.rs:54-88) ----
function clamp01(t) { return Math.min(Math.max(t, 0.0), 1.0) }
function lerp(a, b, t) { return a + (b - a) * t }
function remap(x, a, b) {
    var d = b - a
    if (Math.abs(d) < 1e-6) return x >= b ? 1.0 : 0.0
    return clamp01((x - a) / d)
}
function smoothstep(a, b, x) { var t = remap(x, a, b); return t * t * (3.0 - 2.0 * t) }

// ---- what the open progress p drives (daozai src/app.rs) ----
// content only 'uncovers' with the shape: no scale, clipped to the panel, fades in from 50% (app.rs:4183-4184)
function reveal(p, open) { return open ? smoothstep(0.50, 0.97, p) : smoothstep(0.55, 0.92, p) }
// page turn, e = seconds since the turn (app.rs:2896-2913)
function pageSlideOffset(toOffset, e) { return toOffset * (1.0 - smoothstep(0.0, PAGE_TURN_DURATION, e)) }
function pageOutgoingOpacity(fromOpacity, e) { return fromOpacity * (1.0 - smoothstep(0.0, 0.20, e)) }
function pageOutgoingTitleOpacity(fromOpacity, e) { return fromOpacity * (1.0 - smoothstep(0.0, 0.10, e)) }
function pageHeaderAlpha(e) { return smoothstep(0.10, 0.23, e) }

// anim.rs:81 ease_in_out (cubic)
function easeInOut(t) { t = clamp01(t); return t < 0.5 ? 4.0 * t * t * t : 1.0 - Math.pow(-2.0 * t + 2.0, 3) / 2.0 }
// the pill → top bar morph's path parameter (daozai src/app.rs:5701): m = ease_in_out(smoothstep(0, .85, p))
function barMorph(p) { return easeInOut(smoothstep(0.0, 0.85, p)) }
