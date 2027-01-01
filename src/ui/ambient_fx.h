// Ambient light effects (音乐氛围光, #v1): the analysis the styles need beyond the five song bars. `logBandEdges` maps a
// 1024-point FFT onto kFineBands log-spaced bands (40 Hz .. 16 kHz, each at least one bin, strictly increasing) for the
// spectrum-along-the-outline style; `BeatDetector` finds bass onsets for the ripple and sparkle styles: the bass level
// against its own ~0.7 s average, an adaptive margin from its spread, rising edges only, and at most one beat per
// kRefractoryMs (the approach of Rimlight / nook-notch's transient detector). Pure maths, no Qt, no allocation per frame.
//   auto edges = logBandEdges(48000, 1024, kFineBands, kFineLoHz, kFineHiHz); BeatDetector b(33.3f); b.push(bass);
#pragma once

#include <vector>

namespace island {

constexpr int kFineBands = 32;
constexpr float kFineLoHz = 40.f;
constexpr float kFineHiHz = 16000.f;

// fftSize / 2 is the highest bin; returns bands + 1 bin indices, edges[i] <= bins of band i < edges[i + 1]
std::vector<int> logBandEdges(int rate, int fftSize, int bands, float loHz, float hiHz);

class BeatDetector {
public:
    static constexpr float kAverageMs = 700.f;
    static constexpr float kRefractoryMs = 240.f;
    static constexpr float kMinLevel = 0.12f;  // a bass this quiet never beats (room noise, a fade-out)
    static constexpr float kMinMargin = 0.06f; // over the average, in 0..1 level units
    static constexpr float kSpread = 1.5f;     // margin = max(kMinMargin, kSpread * deviation)

    explicit BeatDetector(float frameMs);
    // one frame's bass level (0..1); true when this frame is a beat
    bool push(float level);
    void reset();

private:
    float m_frameMs;
    float m_alpha;
    float m_average = 0.f;
    float m_deviation = 0.f;
    float m_previous = 0.f;
    float m_since = 1e9f;
};

} // namespace island
