// 岛仔's own spring code (daozai src/anim.rs, included verbatim) driven through 岛仔's morph() targets for three
// scenarios, 60 Hz. Prints CSV: scenario,t,w,h,p,reveal,slide,in_opacity,header. Build: rustc -O daozai_curves.rs
#[allow(dead_code)]
#[path = "../../../daozai/src/anim.rs"]
mod anim;
use anim::{smoothstep, Spring};

const OPEN_W: (f32, f32) = (330.0, 0.70); // daozai src/app.rs:116
const OPEN_H: (f32, f32) = (290.0, 0.74); // :117
const CLOSE: (f32, f32) = (620.0, 1.0); // :119
const SWELL: (f32, f32) = (1.075, 1.13); // :114
const SWELL_K: (f32, f32) = (420.0, 0.8); // :123
const LEAVE_DELAY: f32 = 0.12; // :112
const PAGE_SLIDE: f32 = 32.0; // :124
const PAGE_TURN_DURATION: f32 = 0.34; // :125
const PW: f32 = 419.0;
const DT: f32 = 1.0 / 60.0;

fn reveal(p: f32, open: bool) -> f32 { if open { smoothstep(0.50, 0.97, p) } else { smoothstep(0.55, 0.92, p) } }

struct Isle { w: Spring, h: Spring, ph: Spring, open: bool }
impl Isle {
    // one frame of morph() (daozai src/app.rs:5424-5530), top dock, no taskbar/notice/side
    fn frame(&mut self, want: bool, swell: bool, bw: f32, bh: f32, page_h: f32) {
        if want && !self.open && !swell {
            self.open = true; // expand_page + tune_opening (rate 1)
            self.w.tune(OPEN_W.0, OPEN_W.1); self.h.tune(OPEN_H.0, OPEN_H.1);
        } else if want && !self.open {
            self.w.tune(SWELL_K.0, SWELL_K.1); self.h.tune(SWELL_K.0, SWELL_K.1);
            self.w.target = bw * SWELL.0; self.h.target = bh * SWELL.1;
        } else if !want && self.open {
            self.open = false;
            self.w.tune(CLOSE.0, CLOSE.1); self.h.tune(CLOSE.0, CLOSE.1);
            self.w.target = bw; self.h.target = bh;
        } else if !want {
            self.w.tune(CLOSE.0, CLOSE.1); self.h.tune(CLOSE.0, CLOSE.1);
            self.w.target = bw; self.h.target = bh;
        }
        self.ph.target = page_h;
        if self.open { self.h.target = self.ph.target; self.w.target = PW; }
        self.ph.step(DT);
        let (pw, phh) = (self.w.pos, self.h.pos);
        self.w.step(DT); self.h.step(DT);
        if !self.open {
            if pw >= bw && self.w.pos < bw { self.w.snap(bw); }
            if phh >= bh && self.h.pos < bh { self.h.snap(bh); }
        }
    }
    fn p(&self, bh: f32) -> f32 { (self.h.pos - bh) / (self.ph.pos - bh).max(1.0) }
}

fn main() {
    let (bw, bh) = (163.0f32, 30.0f32); // resident bar (BAR_W, BAR_H)
    println!("scenario,t,w,h,p,reveal,slide,in_opacity,header");
    // open: hover at t=0, dwell 0.20 s (swell), then open to a 232 px page (weather)
    let mut s = Isle { w: Spring::new(bw, CLOSE.0, CLOSE.1), h: Spring::new(bh, CLOSE.0, CLOSE.1), ph: Spring::new(232.0, OPEN_H.0, OPEN_H.1), open: false };
    for i in 0..=90 { let t = i as f32 * DT;
        println!("open,{t:.4},{:.4},{:.4},{:.4},{:.4},,,", s.w.pos, s.h.pos, s.p(bh), reveal(s.p(bh), s.open));
        s.frame(true, t + 1e-4 < 0.20, bw, bh, 232.0); }
    // close: from the open 419x232, pointer leaves at t=0, LEAVE_DELAY then CLOSE
    let mut s = Isle { w: Spring::new(PW, CLOSE.0, CLOSE.1), h: Spring::new(232.0, CLOSE.0, CLOSE.1), ph: Spring::new(232.0, OPEN_H.0, OPEN_H.1), open: true };
    for i in 0..=60 { let t = i as f32 * DT;
        println!("close,{t:.4},{:.4},{:.4},{:.4},{:.4},,,", s.w.pos, s.h.pos, s.p(bh), reveal(s.p(bh), s.open));
        s.frame(t + 1e-4 < LEAVE_DELAY, false, bw, bh, 232.0); }
    // page change: open on a 232 page, turn to a 360 page (performance) at t=0
    let mut s = Isle { w: Spring::new(PW, OPEN_W.0, OPEN_W.1), h: Spring::new(232.0, OPEN_H.0, OPEN_H.1), ph: Spring::new(232.0, OPEN_H.0, OPEN_H.1), open: true };
    for i in 0..=60 { let t = i as f32 * DT;
        let slide = PAGE_SLIDE * (1.0 - smoothstep(0.0, PAGE_TURN_DURATION, t)); // app.rs:2897
        let inop = 1.0 - (1.0 - smoothstep(0.0, 0.20, t)); // app.rs:2902, 6049
        let header = smoothstep(0.10, 0.23, t); // app.rs:2910
        println!("page,{t:.4},{:.4},{:.4},{:.4},{:.4},{slide:.4},{inop:.4},{header:.4}", s.w.pos, s.h.pos, s.p(bh), reveal(s.p(bh), s.open));
        s.frame(true, false, bw, bh, 360.0); }
}
