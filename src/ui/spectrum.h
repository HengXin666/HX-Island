// Spectrum: mono float samples in, the song's levels out at a fixed rate (60 a second), for the song bars and the
// ambient light (#134). A 1024-point FFT (Hann window) of the newest samples every `hop` samples, power summed per band.
// `bands` / `level` are absolute loudness (dB mapped to 0..1) for the song bars. `bass`, `fine` and `light` are each
// band against its own running average (AutoGain), so a quiet song and a loud mastered one both move, and a kick still
// stands out over a bass line that never stops. Every shown value jumps up in ~10 ms and falls back with gravity (Bar).
// `beat` is an onset in the spectral flux (the dB rise per FFT bin, low end weighted over the full band) against an
// adaptive threshold (BeatDetector); `pulse` jumps to the beat's strength on it and falls off (kPulseMs), so every style
// can hit on the drum. Silent (the raw sound under kQuietDb for kSilentFrames frames and every value fallen) stops the
// output: the caller stops redrawing. No allocation after construction, no Qt: it runs on PipeWire's thread.
//   Spectrum s(48000); s.push(samples, n, [](const Spectrum::Frame &f) { ... }); // f.fine, f.bass, f.pulse, f.beat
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
    static constexpr int kFramesPerSecond = 60;
    static constexpr int kSilentFrames = 30; // 0.5 s
    static constexpr int kLights = 3;        // low (bass, low mid), mid, high (presence, air)
    static constexpr float kPulseMs = 180.f; // a beat's pulse falls off with this time constant
    struct Frame {
        std::array<float, kBands> bands{};
        float level = 0.f;
        float bass = 0.f;
        std::array<float, kLights> light{};
        std::array<float, kFineBands> fine{}; // log bands 40 Hz .. 16 kHz, each against its own average
        float pulse = 0.f;                    // 0..1: the last beat, falling off
        float flux = 0.f;                     // onset strength and the detector's threshold (HX_ISLAND_AUDIOLOG)
        float threshold = 0.f;
        bool beat = false;                    // an onset this frame
        bool audible = false;
    };

    explicit Spectrum(int rate, int framesPerSecond = kFramesPerSecond);

    // calls `out` for each frame completed by these samples while audible, and once when it turns silent
    void push(const float *samples, std::size_t n, const std::function<void(const Frame &)> &out);
    bool audible() const { return m_audible; }
    int hop() const { return m_hop; }

private:
    void analyse();
    float bandDb(int from, int to) const;

    int m_rate;
    int m_hop;
    float m_dt; // seconds per frame
    std::vector<float> m_ring;
    std::size_t m_write = 0;
    int m_sinceFrame = 0;
    std::vector<float> m_window;
    std::vector<std::complex<float>> m_fft;
    std::vector<float> m_db;     // this frame's dB per bin
    std::vector<float> m_prevDb; // the last frame's, for the flux
    std::array<int, kBands + 1> m_edges{}; // FFT bins
    std::vector<int> m_fineEdges;          // FFT bins of the fine bands
    int m_lowBin;                          // bins below ~160 Hz: the kick
    int m_highBin;                         // the flux ignores bins above ~10 kHz
    std::array<Bar, kBands> m_bandBars{};
    Bar m_levelBar;
    std::array<AutoGain, kFineBands> m_fineGain{};
    std::array<Bar, kFineBands> m_fineBars{};
    AutoGain m_bassGain;
    Bar m_bassBar;
    std::array<AutoGain, kLights> m_lightGain{};
    std::array<float, kLights> m_lightAverage{};
    std::array<Bar, kLights> m_lightBars{};
    BeatDetector m_beat;
    Frame m_frame;
    int m_quiet = kSilentFrames;
    bool m_primed = false; // the flux has a last frame to compare with (not the silence before the song)
    bool m_audible = false;
};

} // namespace island
