#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nk {

struct SnapshotNeuron {
    std::uint32_t slot;
    float         activation;
    std::uint16_t connection_count;  // out-degree
    std::uint16_t indegree;          // in-degree
    bool          sensory;
};

struct SnapshotEdge {
    std::uint32_t from_slot;
    std::uint32_t to_slot;
    float         strength;
};

struct SnapshotStats {
    std::uint32_t live_neurons   = 0;
    std::uint32_t edge_count     = 0;
    float         mean_strength  = 0.0f;
    std::uint32_t largest_cc     = 0;
};

struct Snapshot {
    std::uint64_t                tick = 0;
    std::uint32_t                grid_width      = 0;
    std::uint32_t                grid_height     = 0;
    std::uint16_t                max_connections = 1;
    SnapshotStats                stats{};
    std::vector<SnapshotNeuron>  neurons;
    std::vector<SnapshotEdge>    edges;

    // Output stream: completed lines (newest-last) + the partial current line.
    std::vector<std::string>     output_lines;
    std::string                  output_current;
};

}  // namespace nk
