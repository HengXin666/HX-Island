#include "ui/ambient_fx.h"

#include <algorithm>
#include <cmath>

namespace island {

std::vector<int> logBandEdges(int rate, int fftSize, int bands, float loHz, float hiHz) {
    const int top = std::max(2, fftSize / 2);
    bands = std::clamp(bands, 1, top - 1);
    const float binHz = float(rate) / float(std::max(1, fftSize));
    loHz = std::max(loHz, binHz);
    hiHz = std::clamp(hiHz, loHz * 1.01f, float(rate) / 2.f);
    std::vector<int> edges(bands + 1);
    for (int b = 0; b <= bands; ++b) {
        const float hz = loHz * std::pow(hiHz / loHz, float(b) / float(bands));
        edges[b] = std::clamp(int(std::lround(hz / binHz)), 1, top);
    }
    // each band at least one bin: push up from the bottom, then pull down from the top so the last edge fits
    for (int b = 1; b <= bands; ++b)
        edges[b] = std::max(edges[b], edges[b - 1] + 1);
    edges[bands] = std::min(edges[bands], top);
    for (int b = bands - 1; b >= 0; --b)
        edges[b] = std::min(edges[b], edges[b + 1] - 1);
    return edges;
}

float AutoGain::push(float db, float lowest, float dt) {
    // silence (a gap between hits) leaves the average alone; a band coming in from silence starts at its own level
    if (db <= kSilentDb) {
        average = std::max(average, lowest);
        return 0.f;
    }
    average = average <= kSilentDb ? db : average + (db - average) * (1.f - std::exp(-dt / kAverageS));
    average = std::max(average, lowest);
    const float u = std::clamp((db - (average + kHeadroomDb - kRangeDb)) / kRangeDb, 0.f, 1.f);
    return u * u; // the top of the range, where the hits are, gets most of the height
}

float Bar::push(float target, float dt) {
    if (target >= shown) {
        shown += (target - shown) * (1.f - std::exp(-1000.f * dt / kAttackMs));
        speed = 0.f;
    } else {
        speed += kGravity * dt;
        shown = std::max(target, shown - speed * dt);
    }
    return shown;
}

BeatDetector::BeatDetector(float frameMs)
    : m_frameMs(std::max(1.f, frameMs)), m_alpha(1.f - std::exp(-m_frameMs / kAverageMs)),
      m_peakFall(std::exp(-m_frameMs / kPeakMs)) {}

bool BeatDetector::push(float flux, bool loud) {
    m_since += m_frameMs;
    m_threshold = std::max(m_average + std::max(kMinMargin, kSpread * m_deviation), kPeakShare * m_peak);
    m_peak = loud ? std::max(flux, m_peak * m_peakFall) : m_peak * m_peakFall;
    const bool over = loud && flux > m_threshold;
    const bool beat = over && !m_over && m_since >= kRefractoryMs;
    if (beat) {
        m_since = 0.f;
        m_strength = std::clamp((flux - m_threshold) / std::max(1e-3f, m_threshold), 0.f, 1.f) * 0.7f + 0.3f;
    }
    m_over = over;
    // a beat's own flux pulls the average up only partly, so a steady 4-on-the-floor keeps beating
    const float x = over ? m_threshold : flux;
    m_deviation += (std::abs(x - m_average) - m_deviation) * m_alpha;
    m_average += (x - m_average) * m_alpha;
    return beat;
}

void BeatDetector::reset() {
    m_average = m_deviation = m_threshold = m_strength = m_peak = 0.f;
    m_over = false;
    m_since = 1e9f;
}

} // namespace island
