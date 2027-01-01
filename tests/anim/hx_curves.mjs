// HX-Island's side: qml/dzanim.js (the file DzSpring.qml and ExpandedView.qml run) stepped through the bindings of
// qml/IslandSurface.qml (wS/hS/pageHS targets, tunes, floor snap, land-on-target when settled), 60 Hz.
// Prints the same CSV as daozai_curves.rs. Run: node hx_curves.mjs
import fs from 'node:fs'
const src = fs.readFileSync(new URL('../../qml/dzanim.js', import.meta.url), 'utf8').replace('.pragma library', '')
const A = new Function(src + '; return {OPEN_W,OPEN_H,CLOSE,SWELL,SWELL_K,LEAVE_DELAY,PAGE_SLIDE,PAGE_TURN_DURATION,damping,step,settled,smoothstep,reveal,pageSlideOffset,pageOutgoingOpacity,pageHeaderAlpha}')()
const DT = 1 / 60, PW = 419
// DzSpring.qml onTriggered
function spring(v) { return { pos: v, vel: 0, target: v, stiffness: 620, zeta: 1, scale: 1, floor: NaN } }
function frame(sp) {
  if (A.settled(sp.pos, sp.vel, sp.target, sp.scale)) return // FrameAnimation not running
  const s = { pos: sp.pos, vel: sp.vel, target: sp.target, k: sp.stiffness, c: A.damping(sp.stiffness, sp.zeta) }
  const prev = s.pos
  A.step(s, DT)
  if (!isNaN(sp.floor) && prev >= sp.floor && s.pos < sp.floor) { s.pos = sp.floor; s.vel = 0 }
  if (A.settled(s.pos, s.vel, sp.target, sp.scale)) { s.pos = sp.target; s.vel = 0 }
  sp.pos = s.pos; sp.vel = s.vel
}
// IslandSurface.qml bindings
function bind(I, open, swelling, restW, restH, pageH) {
  I.ph.target = pageH; I.ph.stiffness = A.OPEN_H[0]; I.ph.zeta = A.OPEN_H[1]
  const K = open ? null : swelling ? A.SWELL_K : A.CLOSE
  I.w.target = open ? PW : swelling ? restW * A.SWELL[0] : restW
  I.w.stiffness = open ? A.OPEN_W[0] : K[0]; I.w.zeta = open ? A.OPEN_W[1] : K[1]; I.w.floor = open ? NaN : restW
  I.h.target = open ? I.ph.target : swelling ? restH * A.SWELL[1] : restH
  I.h.stiffness = open ? A.OPEN_H[0] : K[0]; I.h.zeta = open ? A.OPEN_H[1] : K[1]; I.h.floor = open ? NaN : restH
}
const mk = (w, h, ph) => ({ w: spring(w), h: spring(h), ph: spring(ph) })
const p = (I, bh) => (I.h.pos - bh) / Math.max(1, I.ph.pos - bh)
const f = x => x.toFixed(4)
const out = ['scenario,t,w,h,p,reveal,slide,in_opacity,header']
const bw = 163, bh = 30
let I = mk(bw, bh, 232)
for (let i = 0; i <= 90; ++i) { const t = i * DT, open = t >= 0.20 - 1e-9 && i > 0 ? true : false
  // the state the frame is drawn in is the one the previous frame bound
  out.push(`open,${f(t)},${f(I.w.pos)},${f(I.h.pos)},${f(p(I, bh))},${f(A.reveal(p(I, bh), I.open || false))},,,`)
  const o = t + 1e-4 >= 0.20; I.open = o; bind(I, o, !o, bw, bh, 232); frame(I.ph); frame(I.w); frame(I.h) }
I = mk(PW, 232, 232); I.open = true
for (let i = 0; i <= 60; ++i) { const t = i * DT
  out.push(`close,${f(t)},${f(I.w.pos)},${f(I.h.pos)},${f(p(I, bh))},${f(A.reveal(p(I, bh), I.open))},,,`)
  const o = t + 1e-4 < A.LEAVE_DELAY; I.open = o; bind(I, o, false, bw, bh, 232); frame(I.ph); frame(I.w); frame(I.h) }
I = mk(PW, 232, 232); I.open = true
for (let i = 0; i <= 60; ++i) { const t = i * DT
  out.push(`page,${f(t)},${f(I.w.pos)},${f(I.h.pos)},${f(p(I, bh))},${f(A.reveal(p(I, bh), true))},${f(A.pageSlideOffset(A.PAGE_SLIDE, t))},${f(1 - A.pageOutgoingOpacity(1, t))},${f(A.pageHeaderAlpha(t))}`)
  bind(I, true, false, bw, bh, 360); frame(I.ph); frame(I.w); frame(I.h) }
console.log(out.join('\n'))
