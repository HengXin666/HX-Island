// Spectrum: mono float samples in, a few band levels out at a fixed rate, for the playing song's bars. A 1024-point
// FFT (Hann window) of the newest samples every `hop` samples, power summed per band, dB mapped to 0..1, instant rise
// and a short fall. Silent (every band near zero for kSilentFrames frames) stops the output: the caller stops
// redrawing. No allocation after construction, no Qt: it runs on PipeWire's thread.
//   Spectrum s(48000); s.push(samples, n, [](const Spectrum::Frame &f) { ... }); // f.bands, f.audible
#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <functional>
#include <vector>

namespace island {

class Spectrum {
public:
    static constexpr int kBands = 5;
    static constexpr int kSize = 1024;
    static constexpr int kSilentFrames = 15; // 0.5 s at 30 frames a second
    struct Frame {
        std::array<float, kBands> bands{};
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
    Frame m_frame;
    int m_quiet = kSilentFrames;
    bool m_audible = false;
};

} // namespace island
