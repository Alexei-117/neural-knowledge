#pragma once

#include <neural_knowledge/snapshot.hpp>
#include <neural_knowledge/sim_config.hpp>

#include <cstdint>

namespace nk {

class Arena;

void buildSnapshot(const Arena&    arena,
                   const SimConfig& cfg,
                   std::uint64_t   tick,
                   Snapshot&       out);

}  // namespace nk
