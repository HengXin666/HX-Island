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

BeatDetector::BeatDetector(float frameMs)
    : m_frameMs(std::max(1.f, frameMs)), m_alpha(1.f - std::exp(-m_frameMs / kAverageMs)) {}

bool BeatDetector::push(float level) {
    level = std::clamp(level, 0.f, 1.f);
    m_since += m_frameMs;
    const float margin = std::max(kMinMargin, kSpread * m_deviation);
    const bool beat = level >= kMinLevel && level > m_previous && level - m_average > margin && m_since >= kRefractoryMs;
    if (beat)
        m_since = 0.f;
    m_deviation += (std::abs(level - m_average) - m_deviation) * m_alpha;
    m_average += (level - m_average) * m_alpha;
    m_previous = level;
    return beat;
}

void BeatDetector::reset() {
    m_average = m_deviation = m_previous = 0.f;
    m_since = 1e9f;
}

} // namespace island
