#include "ui/ambient.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace island {

namespace {
constexpr double kTau = 2.0 * std::numbers::pi;
constexpr double kBreathSec = 6.0;                            // the quiet breath
constexpr std::array<double, kGlowLayers> kDriftSec{11.0, 15.0, 13.0}; // co-prime-ish: the pattern never repeats soon
constexpr std::array<double, kGlowLayers> kDriftPhase{0.0, 2.1, 4.2};
constexpr std::array<float, kGlowLayers> kSide{-1.f, 0.f, 1.f};
constexpr float kSideOffset = 10.f; // px the side halos sit out from the centre
constexpr float kDriftPx = 6.f;
} // namespace

std::array<GlowLayer, kGlowLayers> ambientLayers(float level, float bass, double seconds) {
    level = std::clamp(level, 0.f, 1.f);
    bass = std::clamp(bass, 0.f, 1.f);
    const float breath = float(0.5 + 0.5 * std::sin(kTau * seconds / kBreathSec));
    const float energy = std::min(1.f, 0.28f + 0.08f * breath + 0.5f * level + 0.2f * bass);
    std::array<GlowLayer, kGlowLayers> out;
    for (int i = 0; i < kGlowLayers; ++i) {
        const double a = kTau * seconds / kDriftSec[i] + kDriftPhase[i];
        const float wander = float(std::sin(a));
        GlowLayer &g = out[i];
        g.opacity = std::clamp(energy * (0.7f + 0.3f * float(std::cos(a * 0.7))) + (i == 1 ? 0.15f * bass : 0.f), 0.f, 1.f);
        g.dx = kSide[i] * kSideOffset + kDriftPx * wander;
        g.dy = i == 1 ? 1.f + 3.f * bass : 0.5f * kDriftPx * float(std::cos(a));
        g.grow = 2.f + 6.f * level + (i == 1 ? 4.f * bass : 0.f);
    }
    return out;
}

} // namespace island
