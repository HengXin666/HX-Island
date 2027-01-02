// Ambient light effects (音乐氛围光, #v1, #134): the analysis the styles need beyond the five song bars.
// `logBandEdges` maps a 1024-point FFT onto kFineBands log-spaced bands (40 Hz .. 16 kHz, each at least one bin,
// strictly increasing). `AutoGain` maps a band's dB onto 0..1 against that band's own running average: the average sits
// at about half height, kHeadroomDb over it is full, so a quiet song and a loud mastered one both fill the range, a
// steady pad or bass line sits mid-way and a kick still jumps to the top. `Bar` is a
// value shown on screen: it jumps up in about kAttackMs and falls back with gravity, like a spectrum bar.
// `BeatDetector` finds onsets in a spectral flux: over its own running mean by an adaptive margin (a multiple of its
// spread, and a share of the strongest recent onset, so hats between kicks stay under it), on the first frame over it, at most one per kRefractoryMs. Pure maths, no Qt, no allocation per frame.
//   auto edges = logBandEdges(48000, 1024, kFineBands, kFineLoHz, kFineHiHz);
//   AutoGain g; float v = g.push(db, floorDb, dt);  Bar b; b.push(v, dt);  BeatDetector d(16.7f); d.push(flux, loud);
#pragma once

#include <vector>

namespace island {

constexpr int kFineBands = 32;
constexpr float kFineLoHz = 40.f;
constexpr float kFineHiHz = 16000.f;

// fftSize / 2 is the highest bin; returns bands + 1 bin indices, edges[i] <= bins of band i < edges[i + 1]
std::vector<int> logBandEdges(int rate, int fftSize, int bands, float loHz, float hiHz);

struct AutoGain {
    static constexpr float kRangeDb = 24.f;    // 0 .. 1 spans this many dB
    static constexpr float kHeadroomDb = 8.f;  // of which this much over the average
    static constexpr float kAverageS = 1.5f;   // the average's time constant
    static constexpr float kSilentDb = -70.f;
    float peak = -120.f; // the running average, in dB
    // db: this frame's band level; lowest: the average never sits below this (the loudest band's average minus a
    // margin, so a band with only noise stays dark); dt in seconds
    float push(float db, float lowest, float dt);
};

struct Bar {
    static constexpr float kAttackMs = 10.f;
    static constexpr float kGravity = 14.f; // units / s^2: a full bar falls in ~0.38 s, slowly at first
    float shown = 0.f;
    float speed = 0.f;
    float push(float target, float dt);
};

class BeatDetector {
public:
    static constexpr float kAverageMs = 450.f;
    static constexpr float kRefractoryMs = 200.f;
    static constexpr float kSpread = 2.2f;     // margin = max(kMinMargin, kSpread * deviation)
    static constexpr float kMinMargin = 0.8f;  // flux units (mean dB rise per bin)
    static constexpr float kPeakShare = 0.55f; // and at least this share of the strongest recent onset
    static constexpr float kPeakMs = 1500.f;   // which the detector forgets over this long

    explicit BeatDetector(float frameMs);
    // one frame's onset strength (spectral flux) and whether the sound is loud enough to count; true on a beat
    bool push(float flux, bool loud);
    float threshold() const { return m_threshold; }
    float strength() const { return m_strength; } // of the last beat: 0..1, how far over the threshold
    void reset();

private:
    float m_frameMs;
    float m_alpha;
    float m_average = 0.f;
    float m_deviation = 0.f;
    float m_threshold = 0.f;
    float m_peak = 0.f;
    float m_peakFall;
    float m_strength = 0.f;
    bool m_over = false;
    float m_since = 1e9f;
};

} // namespace island
