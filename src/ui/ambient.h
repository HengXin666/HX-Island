// Ambient light: where the three coloured halos around a playing song's island sit and how bright they are, from the
// sound alone (Spectrum::Frame::light): the halo under the island follows the low band, the left one the mids, the
// right one the highs. Each halo brightens and reaches further out as its band hits, and is dark when the band is
// quiet: no clock, no resting glow. Pure maths, called once per frame.
//   const auto layers = ambientLayers(frame.light); // layers[i].opacity, dx, dy, grow (px)
#pragma once

#include <array>

namespace island {

struct GlowLayer {
    float opacity = 0.f; // 0..1, the halo image already carries the peak alpha
    float dx = 0.f;      // offset of the halo's centre from the island's, px
    float dy = 0.f;
    float grow = 0.f;    // how far the halo reaches past its resting size, px
};

constexpr int kGlowLayers = 3; // left (mid), under (low), right (high): one per album art colour

// light: low, mid, high in 0..1
std::array<GlowLayer, kGlowLayers> ambientLayers(const std::array<float, 3> &light);

} // namespace island
