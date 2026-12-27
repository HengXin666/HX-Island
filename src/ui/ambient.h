// Ambient light: where the three coloured halos around a playing song's island sit and how bright they are, from the
// smoothed loudness and bass of the sound (Spectrum) and the time. A slow breath keeps a quiet song visible, each
// halo drifts on its own slow period so the colours wander instead of blinking. Pure maths, called once per frame.
//   const auto layers = ambientLayers(frame.level, frame.bass, seconds); // layers[i].opacity, dx, dy, grow (px)
#pragma once

#include <array>

namespace island {

struct GlowLayer {
    float opacity = 0.f; // 0..1, the halo image already carries the low peak alpha
    float dx = 0.f;      // offset of the halo's centre from the island's, px
    float dy = 0.f;
    float grow = 0.f;    // how far the halo reaches past its resting size, px
};

constexpr int kGlowLayers = 3; // left, under, right: one per album art colour

std::array<GlowLayer, kGlowLayers> ambientLayers(float level, float bass, double seconds);

} // namespace island
