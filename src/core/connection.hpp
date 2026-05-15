#pragma once

#include "handle.hpp"

#include <cstdint>

namespace nk {

struct Connection {
    NeuronHandle  peer{};
    float         strength  = 0.0f;
    std::uint16_t age_ticks = 0;
    std::uint16_t _pad      = 0;
};

static_assert(sizeof(Connection) == 16, "Connection layout drift");

}  // namespace nk
