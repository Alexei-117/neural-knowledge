#pragma once

#include "connection.hpp"

#include <array>
#include <cstdint>
#include <type_traits>

namespace nk {

inline constexpr std::uint16_t kMaxConnHard = 32;

struct Neuron {
    float         activation       = 0.0f;
    float         next_activation  = 0.0f;
    std::uint16_t connection_count = 0;
    std::uint16_t isolation_ticks  = 0;
    std::uint16_t starvation_ticks = 0;
    bool          sensory          = false;
    std::uint8_t  _pad             = 0;

    std::array<Connection, kMaxConnHard> connections{};
};

static_assert(std::is_trivially_copyable_v<Neuron>);

}  // namespace nk
