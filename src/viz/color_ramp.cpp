#include "color_ramp.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace nk::viz {

namespace {

// Anchor stops of the viridis ramp (approximate, linearly interpolated).
struct Stop { float t; float r, g, b; };
constexpr Stop kStops[] = {
    {0.00f, 0.267f, 0.005f, 0.329f},
    {0.13f, 0.282f, 0.140f, 0.458f},
    {0.25f, 0.254f, 0.265f, 0.530f},
    {0.38f, 0.207f, 0.372f, 0.553f},
    {0.50f, 0.164f, 0.471f, 0.558f},
    {0.63f, 0.128f, 0.567f, 0.551f},
    {0.75f, 0.135f, 0.659f, 0.518f},
    {0.88f, 0.267f, 0.749f, 0.441f},
    {1.00f, 0.993f, 0.906f, 0.144f},
};

std::array<std::uint8_t, 256 * 3> build() {
    std::array<std::uint8_t, 256 * 3> out{};
    for (int i = 0; i < 256; ++i) {
        const float t = static_cast<float>(i) / 255.0f;
        // Find bracket.
        std::size_t lo = 0;
        for (std::size_t k = 0; k + 1 < std::size(kStops); ++k) {
            if (kStops[k + 1].t >= t) { lo = k; break; }
        }
        const Stop& a = kStops[lo];
        const Stop& b = kStops[lo + 1];
        const float u = (t - a.t) / std::max(1e-6f, (b.t - a.t));
        const float r = a.r + u * (b.r - a.r);
        const float g = a.g + u * (b.g - a.g);
        const float bl = a.b + u * (b.b - a.b);
        out[static_cast<std::size_t>(i) * 3 + 0] = static_cast<std::uint8_t>(std::round(255.0f * r));
        out[static_cast<std::size_t>(i) * 3 + 1] = static_cast<std::uint8_t>(std::round(255.0f * g));
        out[static_cast<std::size_t>(i) * 3 + 2] = static_cast<std::uint8_t>(std::round(255.0f * bl));
    }
    return out;
}

}  // namespace

const std::array<std::uint8_t, 256 * 3>& viridis256() noexcept {
    static const std::array<std::uint8_t, 256 * 3> kTable = build();
    return kTable;
}

}  // namespace nk::viz
