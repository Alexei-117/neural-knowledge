#pragma once

#include <neural_knowledge/sim_config.hpp>

namespace nk {

class Arena;

void propagate(Arena& arena, const SimConfig& cfg);
void hebbianUpdate(Arena& arena, const SimConfig& cfg);
void globalDecay(Arena& arena, const SimConfig& cfg);
void swapActivations(Arena& arena);

}  // namespace nk
