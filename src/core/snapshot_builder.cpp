#include "snapshot_builder.hpp"

#include "arena.hpp"
#include "neuron.hpp"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace nk {

namespace {

class UnionFind {
public:
    explicit UnionFind(std::uint32_t n) : parent_(n), rank_(n, 0) {
        for (std::uint32_t i = 0; i < n; ++i) parent_[i] = i;
    }
    std::uint32_t find(std::uint32_t x) {
        while (parent_[x] != x) {
            parent_[x] = parent_[parent_[x]];
            x = parent_[x];
        }
        return x;
    }
    void unite(std::uint32_t a, std::uint32_t b) {
        a = find(a);
        b = find(b);
        if (a == b) return;
        if (rank_[a] < rank_[b]) std::swap(a, b);
        parent_[b] = a;
        if (rank_[a] == rank_[b]) ++rank_[a];
    }

private:
    std::vector<std::uint32_t> parent_;
    std::vector<std::uint8_t>  rank_;
};

}  // namespace

void buildSnapshot(const Arena&     arena,
                   const SimConfig& cfg,
                   std::uint64_t    tick,
                   Snapshot&        out) {
    out.tick = tick;
    out.grid_width      = cfg.grid_width;
    out.grid_height     = cfg.grid_height;
    out.max_connections = (cfg.max_connections == 0) ? std::uint16_t{1} : cfg.max_connections;
    out.neurons.clear();
    out.edges.clear();
    out.stats = SnapshotStats{};

    // First pass: collect neuron rows.
    std::unordered_map<std::uint32_t, std::uint32_t> slot_to_dense;
    slot_to_dense.reserve(arena.liveCount());
    out.neurons.reserve(arena.liveCount());

    arena.forEachLive([&](NeuronHandle h, const Neuron& n) {
        slot_to_dense.emplace(h.slot, static_cast<std::uint32_t>(out.neurons.size()));
        out.neurons.push_back(SnapshotNeuron{
            h.slot, n.activation, n.connection_count, n.indegree, n.sensory
        });
    });

    // Second pass: edges. Each Connection becomes one edge in the snapshot.
    double sum_strength = 0.0;
    UnionFind uf(static_cast<std::uint32_t>(out.neurons.size()));

    arena.forEachLive([&](NeuronHandle h, const Neuron& n) {
        auto from_it = slot_to_dense.find(h.slot);
        if (from_it == slot_to_dense.end()) return;
        for (std::uint16_t k = 0; k < n.connection_count; ++k) {
            const Connection& c = n.connections[k];
            const auto* peer = arena.resolve(c.peer);
            if (!peer) continue;
            auto to_it = slot_to_dense.find(c.peer.slot);
            if (to_it == slot_to_dense.end()) continue;
            out.edges.push_back(SnapshotEdge{h.slot, c.peer.slot, c.strength});
            sum_strength += static_cast<double>(c.strength);
            uf.unite(from_it->second, to_it->second);
        }
    });

    // Stats.
    out.stats.live_neurons  = arena.liveCount();
    out.stats.edge_count    = static_cast<std::uint32_t>(out.edges.size());
    out.stats.mean_strength = (out.stats.edge_count > 0)
        ? static_cast<float>(sum_strength / out.stats.edge_count)
        : 0.0f;

    if (!out.neurons.empty()) {
        std::vector<std::uint32_t> sizes(out.neurons.size(), 0);
        for (std::uint32_t i = 0; i < out.neurons.size(); ++i) {
            ++sizes[uf.find(i)];
        }
        out.stats.largest_cc = *std::max_element(sizes.begin(), sizes.end());
    } else {
        out.stats.largest_cc = 0;
    }
}

}  // namespace nk
