#pragma once

#include <cstdint>

namespace nk {

struct NeuronHandle {
    std::uint32_t slot       = 0;
    std::uint32_t generation = 0;  // 0 == null / never-allocated

    constexpr bool isNull() const noexcept { return generation == 0; }

    friend constexpr bool operator==(NeuronHandle, NeuronHandle) noexcept = default;
};

}  // namespace nk
