#pragma once

#include "neuron.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <cstdint>

namespace nk {

class Arena;
class Rng;

void pruneConnections(Arena& arena, const SimConfig& cfg);
void attemptConnect (Arena& arena, const SimConfig& cfg, Rng& rng);
void updateIsolation(Arena& arena, const SimConfig& cfg, Rng& rng, std::uint64_t tick);
void movementStep   (Arena& arena, const SimConfig& cfg, Rng& rng);
void deathPass      (Arena& arena, const SimConfig& cfg);
void birthPass      (Arena& arena, const SimConfig& cfg, Rng& rng);

// Helper exposed for tests.
bool alreadyConnected(const Neuron& n, NeuronHandle peer) noexcept;

}  // namespace nk
