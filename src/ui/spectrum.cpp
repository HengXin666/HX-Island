#include "ui/spectrum.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace island {

namespace {

// band edges in Hz: bass, low mid, mid, presence, air
constexpr std::array<float, Spectrum::kBands + 1> kEdgesHz{45.f, 180.f, 500.f, 1400.f, 3500.f, 10000.f};
constexpr float kFloorDb = -48.f; // 0 on the bar
constexpr float kTopDb = -6.f;    // full bar
constexpr float kFall = 0.72f;    // per frame: a bar loses 28 % of its height when the sound drops
constexpr float kQuiet = 0.03f;

void fft(std::vector<std::complex<float>> &a) {
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const float ang = -2.f * std::numbers::pi_v<float> / float(len);
        const std::complex<float> wl(std::cos(ang), std::sin(ang));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.f, 0.f);
            for (std::size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

} // namespace

Spectrum::Spectrum(int rate, int framesPerSecond)
    : m_rate(rate), m_hop(std::max(1, rate / std::max(1, framesPerSecond))), m_ring(kSize, 0.f), m_window(kSize),
      m_fft(kSize) {
    for (int i = 0; i < kSize; ++i)
        m_window[i] = 0.5f - 0.5f * std::cos(2.f * std::numbers::pi_v<float> * float(i) / float(kSize - 1));
    const float binHz = float(rate) / float(kSize);
    for (int b = 0; b <= kBands; ++b)
        m_edges[b] = std::clamp(int(std::lround(kEdgesHz[b] / binHz)), 1, kSize / 2);
    for (int b = 1; b <= kBands; ++b)
        m_edges[b] = std::max(m_edges[b], m_edges[b - 1] + 1);
}

void Spectrum::push(const float *samples, std::size_t n, const std::function<void(const Frame &)> &out) {
    for (std::size_t i = 0; i < n; ++i) {
        m_ring[m_write] = samples[i];
        m_write = (m_write + 1) % kSize;
        if (++m_sinceFrame < m_hop)
            continue;
        m_sinceFrame = 0;
        const bool was = m_audible;
        analyse();
        if (m_audible || was)
            out(m_frame);
    }
}

void Spectrum::analyse() {
    for (int i = 0; i < kSize; ++i)
        m_fft[i] = {m_ring[(m_write + i) % kSize] * m_window[i], 0.f};
    fft(m_fft);
    // a full-scale sine lands at 0 dB: the Hann peak bin is N/4, its two neighbours N/8
    const float norm = float(kSize / 4) * float(kSize / 4) * 1.5f;
    bool loud = false;
    for (int b = 0; b < kBands; ++b) {
        float power = 0.f;
        for (int k = m_edges[b]; k < m_edges[b + 1]; ++k)
            power += std::norm(m_fft[k]);
        const float db = 10.f * std::log10(power / norm + 1e-12f);
        const float level = std::clamp((db - kFloorDb) / (kTopDb - kFloorDb), 0.f, 1.f);
        float &shown = m_frame.bands[b];
        shown = std::max(level, shown * kFall);
        loud = loud || shown > kQuiet;
    }
    m_quiet = loud ? 0 : m_quiet + 1;
    m_audible = m_quiet < kSilentFrames;
    m_frame.audible = m_audible;
    if (!m_audible)
        m_frame.bands.fill(0.f);
}

} // namespace island
