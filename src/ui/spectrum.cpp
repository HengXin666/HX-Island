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
constexpr float kLevelFloorDb = -50.f; // loudness of the whole window: quiet passage .. mastered pop chorus
constexpr float kLevelTopDb = -10.f;
constexpr float kQuiet = 0.03f;

float toUnit(float db, float floor, float top) { return std::clamp((db - floor) / (top - floor), 0.f, 1.f); }

// one envelope step: rise by `attack` of the distance, fall by `release`
float follow(float shown, float target, float attack, float release) {
    return shown + (target - shown) * (target > shown ? attack : release);
}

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
      m_fft(kSize), m_fineEdges(logBandEdges(rate, kSize, kFineBands, kFineLoHz, kFineHiHz)),
      m_beat(1000.f * float(m_hop) / float(rate)) {
    const float frameMs = 1000.f * float(m_hop) / float(rate);
    m_fineAttack = 1.f - std::exp(-frameMs / kFineAttackMs);
    m_fineRelease = 1.f - std::exp(-frameMs / kFineReleaseMs);
    m_attack = 1.f - std::exp(-frameMs / kAttackMs);
    m_release = 1.f - std::exp(-frameMs / kReleaseMs);
    m_lightAttack = 1.f - std::exp(-frameMs / kLightAttackMs);
    m_lightRelease = 1.f - std::exp(-frameMs / kLightReleaseMs);
    m_lightAverage = 1.f - std::exp(-frameMs / kLightAverageMs);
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
    float sumSquares = 0.f;
    for (int i = 0; i < kSize; ++i) {
        const float x = m_ring[(m_write + i) % kSize];
        sumSquares += x * x;
        m_fft[i] = {x * m_window[i], 0.f};
    }
    fft(m_fft);
    // a full-scale sine lands at 0 dB: the Hann peak bin is N/4, its two neighbours N/8
    const float norm = float(kSize / 4) * float(kSize / 4) * 1.5f;
    bool loud = false;
    bool lit = false;
    std::array<float, kBands> raw{};
    for (int b = 0; b < kBands; ++b) {
        float power = 0.f;
        for (int k = m_edges[b]; k < m_edges[b + 1]; ++k)
            power += std::norm(m_fft[k]);
        const float level = toUnit(10.f * std::log10(power / norm + 1e-12f), kFloorDb, kTopDb);
        raw[b] = level;
        float &shown = m_frame.bands[b];
        shown = follow(shown, level, m_attack, m_release);
        loud = loud || level > kQuiet;
        lit = lit || shown > kQuiet;
    }
    // RMS of a full-scale sine is -3 dB
    const float rmsDb = 10.f * std::log10(sumSquares / float(kSize) + 1e-12f) + 3.f;
    m_frame.level = follow(m_frame.level, toUnit(rmsDb, kLevelFloorDb, kLevelTopDb), m_attack, m_release);
    m_frame.bass = m_frame.bands[0];
    const std::array<float, kLights> group{std::max(raw[0], raw[1]), raw[2], std::max(raw[3], raw[4])};
    for (int g = 0; g < kLights; ++g) {
        m_average[g] += (group[g] - m_average[g]) * m_lightAverage;
        const float drive = std::clamp(0.3f * group[g] + 2.f * std::max(0.f, group[g] - m_average[g]), 0.f, 1.f);
        m_frame.light[g] = follow(m_frame.light[g], drive, m_lightAttack, m_lightRelease);
        lit = lit || m_frame.light[g] > kQuiet;
    }
    for (int b = 0; b < kFineBands; ++b) {
        float power = 0.f;
        for (int k = m_fineEdges[b]; k < m_fineEdges[b + 1]; ++k)
            power += std::norm(m_fft[k]);
        const float level = toUnit(10.f * std::log10(power / norm + 1e-12f), kFloorDb, kTopDb);
        m_frame.fine[b] = follow(m_frame.fine[b], level, m_fineAttack, m_fineRelease);
    }
    m_frame.beat = m_beat.push(std::max(raw[0], raw[1]));
    lit = lit || m_frame.level > kQuiet;
    m_quiet = loud ? 0 : m_quiet + 1;
    m_audible = m_quiet < kSilentFrames || lit;
    m_frame.audible = m_audible;
    if (!m_audible) {
        m_frame.bands.fill(0.f);
        m_frame.light.fill(0.f);
        m_frame.fine.fill(0.f);
        m_frame.beat = false;
        m_beat.reset();
        m_average.fill(0.f);
        m_frame.level = m_frame.bass = 0.f;
    }
}

} // namespace island
