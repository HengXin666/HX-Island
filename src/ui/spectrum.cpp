#include "ui/spectrum.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace island {

namespace {

// band edges in Hz: bass, low mid, mid, presence, air
constexpr std::array<float, Spectrum::kBands + 1> kEdgesHz{45.f, 180.f, 500.f, 1400.f, 3500.f, 10000.f};
constexpr std::array<float, Spectrum::kLights + 1> kLightHz{45.f, 500.f, 3500.f, 16000.f};
constexpr float kFloorDb = -48.f; // 0 on a song bar
constexpr float kTopDb = -6.f;    // full bar
constexpr float kLevelFloorDb = -50.f; // loudness of the whole window: quiet passage .. mastered pop chorus
constexpr float kLevelTopDb = -10.f;
constexpr float kQuietDb = -50.f;   // a band under this is not sound (room noise, dither)
constexpr float kBandSpreadDb = 30.f; // a fine band's average never sits further than this under the loudest one's
constexpr float kLightSpreadDb = 15.f; // nor a halo's (wide bands: a click's splatter must not light them)
constexpr float kBinFloorDb = -60.f;  // the flux ignores a bin this far under the frame's loudest
constexpr float kRestWeight = 0.3f;   // the bins over the kick's count this much in the flux (hats, snares)
constexpr float kShown = 0.02f;
constexpr float kLightAverageMs = 400.f;

float toUnit(float db, float floor, float top) { return std::clamp((db - floor) / (top - floor), 0.f, 1.f); }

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

int bin(float hz, int rate) { return std::clamp(int(std::lround(hz * Spectrum::kSize / float(rate))), 1, Spectrum::kSize / 2); }

} // namespace

Spectrum::Spectrum(int rate, int framesPerSecond)
    : m_rate(rate), m_hop(std::max(1, rate / std::max(1, framesPerSecond))), m_dt(float(m_hop) / float(rate)),
      m_ring(kSize, 0.f), m_window(kSize), m_fft(kSize), m_db(kSize / 2 + 1, -120.f), m_prevDb(kSize / 2 + 1, -120.f),
      m_fineEdges(logBandEdges(rate, kSize, kFineBands, kFineLoHz, kFineHiHz)), m_lowBin(bin(160.f, rate)),
      m_highBin(bin(10000.f, rate)), m_beat(1000.f * m_dt) {
    for (int i = 0; i < kSize; ++i)
        m_window[i] = 0.5f - 0.5f * std::cos(2.f * std::numbers::pi_v<float> * float(i) / float(kSize - 1));
    for (int b = 0; b <= kBands; ++b)
        m_edges[b] = bin(kEdgesHz[b], rate);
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

// a full-scale sine lands at 0 dB: the Hann peak bin is N/4, its two neighbours N/8
float Spectrum::bandDb(int from, int to) const {
    constexpr float norm = float(kSize / 4) * float(kSize / 4) * 1.5f;
    float power = 0.f;
    for (int k = from; k < to; ++k)
        power += std::norm(m_fft[k]);
    return 10.f * std::log10(power / norm + 1e-12f);
}

void Spectrum::analyse() {
    float sumSquares = 0.f;
    for (int i = 0; i < kSize; ++i) {
        const float x = m_ring[(m_write + i) % kSize];
        sumSquares += x * x;
        m_fft[i] = {x * m_window[i], 0.f};
    }
    fft(m_fft);
    const float dt = m_dt;
    bool loud = false;
    bool lit = false;

    // the song bars: absolute loudness
    for (int b = 0; b < kBands; ++b) {
        const float db = bandDb(m_edges[b], m_edges[b + 1]);
        loud = loud || db > kQuietDb;
        m_frame.bands[b] = m_bandBars[b].push(toUnit(db, kFloorDb, kTopDb), dt);
        lit = lit || m_frame.bands[b] > kShown;
    }
    // RMS of a full-scale sine is -3 dB
    const float rmsDb = 10.f * std::log10(sumSquares / float(kSize) + 1e-12f) + 3.f;
    m_frame.level = m_levelBar.push(toUnit(rmsDb, kLevelFloorDb, kLevelTopDb), dt);

    // the ambient light: each band against its own average, held near the loudest band's
    std::array<float, kFineBands> fineDb{};
    std::array<float, kLights> lightDb{};
    float loudestFine = -120.f, loudestLight = -120.f;
    for (int g = 0; g < kLights; ++g) {
        lightDb[g] = bandDb(bin(kLightHz[g], m_rate), bin(kLightHz[g + 1], m_rate));
        loudestLight = std::max(loudestLight, m_lightGain[g].average);
    }
    for (int b = 0; b < kFineBands; ++b) {
        fineDb[b] = bandDb(m_fineEdges[b], m_fineEdges[b + 1]);
        loudestFine = std::max(loudestFine, m_fineGain[b].average);
    }
    const float lowest = loudestFine - kBandSpreadDb;
    for (int b = 0; b < kFineBands; ++b) {
        m_frame.fine[b] = m_fineBars[b].push(m_fineGain[b].push(fineDb[b], lowest, dt), dt);
        lit = lit || m_frame.fine[b] > kShown;
    }
    m_frame.bass = m_bassBar.push(m_bassGain.push(bandDb(m_edges[0], m_edges[1]), lowest, dt), dt);

    // the flux: how far each bin rose since the last frame, in dB: the kick's bins, plus some of the rest
    float top = -120.f;
    for (int k = 1; k <= m_highBin; ++k) {
        m_db[k] = 10.f * std::log10(std::norm(m_fft[k]) + 1e-12f);
        top = std::max(top, m_db[k]);
    }
    const float floor = top + kBinFloorDb;
    float low = 0.f, all = 0.f;
    for (int k = 1; k <= m_highBin; ++k) {
        const float rise = std::max(0.f, std::max(m_db[k], floor) - std::max(m_prevDb[k], floor));
        (k <= m_lowBin ? low : all) += rise;
        m_prevDb[k] = m_db[k];
    }
    m_frame.flux = m_primed ? low / float(m_lowBin) + kRestWeight * all / float(m_highBin - m_lowBin) : 0.f;
    m_primed = loud;
    m_frame.beat = m_beat.push(m_frame.flux, loud);
    m_frame.threshold = m_beat.threshold();
    const float pulse = m_frame.beat ? m_beat.strength() : m_frame.pulse * std::exp(-1000.f * dt / kPulseMs);
    m_frame.pulse = std::max(pulse, 0.f);

    // the three halos: a steady part, how far the band is over its own short average, and the beat for the low one
    const float lightAverage = 1.f - std::exp(-1000.f * dt / kLightAverageMs);
    for (int g = 0; g < kLights; ++g) {
        const float v = m_lightGain[g].push(lightDb[g], loudestLight - kLightSpreadDb, dt);
        m_lightAverage[g] += (v - m_lightAverage[g]) * lightAverage;
        float drive = 0.3f * v + 2.f * std::max(0.f, v - m_lightAverage[g]);
        if (g == 0)
            drive += 0.7f * m_frame.pulse;
        m_frame.light[g] = m_lightBars[g].push(std::clamp(drive, 0.f, 1.f), dt);
        lit = lit || m_frame.light[g] > kShown;
    }

    lit = lit || m_frame.level > kShown || m_frame.pulse > kShown;
    m_quiet = loud ? 0 : m_quiet + 1;
    m_audible = m_quiet < kSilentFrames || lit;
    m_frame.audible = m_audible;
    if (!m_audible) {
        m_frame = Frame{};
        m_bandBars.fill({});
        m_fineBars.fill({});
        m_lightBars.fill({});
        m_levelBar = m_bassBar = {};
        m_fineGain.fill({});
        m_lightGain.fill({});
        m_bassGain = {};
        m_lightAverage.fill(0.f);
        m_beat.reset();
    }
}

} // namespace island
