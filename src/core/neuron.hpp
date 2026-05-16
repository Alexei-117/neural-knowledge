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
    std::uint16_t connection_count = 0;   // out-degree (edges sourced here)
    std::uint16_t indegree         = 0;   // in-degree (edges other neurons aim at us)
    std::uint16_t isolation_ticks  = 0;
    std::uint16_t starvation_ticks = 0;
    bool          sensory          = false;   // immortal input slot
    bool          is_output        = false;   // immortal output slot

    std::array<Connection, kMaxConnHard> connections{};
};

static_assert(std::is_trivially_copyable_v<Neuron>);

}  // namespace nk
