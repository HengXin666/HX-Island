// Spectrum: mono float samples in, a few smoothed levels out at a fixed rate, for the song bars and the ambient light.
// A 1024-point FFT (Hann window) of the newest samples every `hop` samples, power summed per band, dB mapped to 0..1,
// then an envelope per value: it rises with kAttackMs and falls with kReleaseMs, so a frame never jumps. `level` is
// the loudness of the whole window, `bass` the lowest band. `light` is the ambient light's drive for three band
// groups (low, mid, high): a steady part plus how far the band is over its own slow average (a beat stands out even in
// loud mastered music), rising in kLightAttackMs and falling in kLightReleaseMs, so it pulses with the song. Silent (the raw sound near zero for kSilentFrames frames
// and every envelope faded out) stops the output: the caller stops redrawing. No allocation after construction, no
// Qt: it runs on PipeWire's thread.
//   Spectrum s(48000); s.push(samples, n, [](const Spectrum::Frame &f) { ... }); // f.bands, f.level, f.bass
#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <functional>
#include <vector>

#include "ui/ambient_fx.h"

namespace island {

class Spectrum {
public:
    static constexpr int kBands = 5;
    static constexpr int kSize = 1024;
    static constexpr int kSilentFrames = 15; // 0.5 s at 30 frames a second
    static constexpr float kAttackMs = 100.f;
    static constexpr float kReleaseMs = 500.f;
    static constexpr int kLights = 3;               // low (bass, low mid), mid, high (presence, air)
    static constexpr float kLightAttackMs = 30.f;
    static constexpr float kLightReleaseMs = 180.f;
    static constexpr float kLightAverageMs = 1200.f; // what "over its average" is measured against
    static constexpr float kFineAttackMs = 40.f;
    static constexpr float kFineReleaseMs = 260.f;
    struct Frame {
        std::array<float, kBands> bands{};
        float level = 0.f;
        float bass = 0.f;
        std::array<float, kLights> light{};
        std::array<float, kFineBands> fine{}; // the ambient light's spectrum style: log bands 40 Hz .. 16 kHz
        bool beat = false;                    // a bass onset this frame (BeatDetector)
        bool audible = false;
    };

    explicit Spectrum(int rate, int framesPerSecond = 30);

    // calls `out` for each frame completed by these samples while audible, and once when it turns silent
    void push(const float *samples, std::size_t n, const std::function<void(const Frame &)> &out);
    bool audible() const { return m_audible; }
    int hop() const { return m_hop; }

private:
    void analyse();

    int m_rate;
    int m_hop;
    std::vector<float> m_ring;
    std::size_t m_write = 0;
    int m_sinceFrame = 0;
    std::vector<float> m_window;
    std::vector<std::complex<float>> m_fft;
    std::array<int, kBands + 1> m_edges{}; // FFT bins
    float m_attack;  // envelope step per frame towards a louder value
    float m_release; // and towards a quieter one
    float m_lightAttack;
    float m_lightRelease;
    float m_lightAverage;
    std::array<float, kLights> m_average{}; // slow average of each light group's raw level
    std::vector<int> m_fineEdges;           // FFT bins of the fine bands
    float m_fineAttack;
    float m_fineRelease;
    BeatDetector m_beat;
    Frame m_frame;
    int m_quiet = kSilentFrames;
    bool m_audible = false;
};

} // namespace island
