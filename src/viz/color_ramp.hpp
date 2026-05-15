#pragma once

#include <array>
#include <cstdint>

namespace nk::viz {

// 256-entry viridis-like ramp (RGB, 8-bit per channel).
const std::array<std::uint8_t, 256 * 3>& viridis256() noexcept;

}  // namespace nk::viz
