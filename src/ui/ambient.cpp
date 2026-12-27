#include "ui/ambient.h"

#include <algorithm>

namespace island {

namespace {
constexpr std::array<int, kGlowLayers> kBand{1, 0, 2}; // left: mid, under: low, right: high
constexpr std::array<float, kGlowLayers> kSide{-1.f, 0.f, 1.f};
constexpr float kSidePx = 4.f;   // the side halos sit out this far at rest
constexpr float kPushPx = 10.f;  // and move out this much more on a hit
constexpr float kReachPx = 12.f; // how much further a halo reaches on a full hit
constexpr float kDropPx = 5.f;   // the low halo also sinks below the island on a hit
} // namespace

std::array<GlowLayer, kGlowLayers> ambientLayers(const std::array<float, 3> &light) {
    std::array<GlowLayer, kGlowLayers> out;
    for (int i = 0; i < kGlowLayers; ++i) {
        const float v = std::clamp(light[kBand[i]], 0.f, 1.f);
        GlowLayer &g = out[i];
        g.opacity = v;
        g.dx = kSide[i] * (kSidePx + kPushPx * v);
        g.dy = i == 1 ? kDropPx * v : 0.f;
        g.grow = kReachPx * v;
    }
    return out;
}

} // namespace island
