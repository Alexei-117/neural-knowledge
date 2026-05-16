#include "plasticity.hpp"

#include "arena.hpp"
#include "rng.hpp"

#include <algorithm>
#include <vector>

namespace nk {

namespace {

// Strict total-degree budget (in + out) for a neuron under max_connections.
inline bool atDegreeCap(const Neuron& n, std::uint16_t max_conn) noexcept {
    return static_cast<unsigned>(n.connection_count) +
           static_cast<unsigned>(n.indegree) >= max_conn;
}

}  // namespace

bool alreadyConnected(const Neuron& n, NeuronHandle peer) noexcept {
    for (std::uint16_t k = 0; k < n.connection_count; ++k) {
        if (n.connections[k].peer == peer) return true;
    }
    return false;
}

void pruneConnections(Arena& arena, const SimConfig& cfg) {
    arena.forEachLive([&](NeuronHandle /*h*/, Neuron& n) {
        for (std::uint16_t k = 0; k < n.connection_count;) {
            Connection& c = n.connections[k];
            Neuron* peer = arena.resolve(c.peer);
            const bool dead_peer = (peer == nullptr);
            const bool weak      = (c.strength <= cfg.strength_prune_eps);
            if (dead_peer || weak) {
                // Removing this outgoing edge means the live peer (if any)
                // loses one incoming.
                if (!dead_peer && peer->indegree > 0) {
                    --peer->indegree;
                }
                n.connections[k] = n.connections[n.connection_count - 1u];
                n.connection_count = static_cast<std::uint16_t>(n.connection_count - 1u);
            } else {
                ++k;
            }
        }
    });
}

void attemptConnect(Arena& arena, const SimConfig& cfg, Rng& rng) {
    std::vector<NeuronHandle> candidates;
    candidates.reserve(32);

    arena.forEachLive([&](NeuronHandle h, Neuron& n) {
        // Total-degree gate on the source.
        if (atDegreeCap(n, cfg.max_connections)) return;
        candidates.clear();
        arena.neighbors(h.slot, cfg.neighbor_radius, candidates);
        if (candidates.empty()) return;
        std::shuffle(candidates.begin(), candidates.end(), rng);
        for (const NeuronHandle cand : candidates) {
            if (cand == h) continue;
            if (alreadyConnected(n, cand)) continue;
            Neuron* peer = arena.resolve(cand);
            if (!peer) continue;
            // Total-degree gate on the target — adding this edge would
            // bump peer.indegree, so peer must have at least one unit of
            // headroom right now.
            if (atDegreeCap(*peer, cfg.max_connections)) continue;
            // Mint and accumulate both endpoints' counters.
            n.connections[n.connection_count] =
                Connection{cand, cfg.initial_strength, 0, 0};
            n.connection_count = static_cast<std::uint16_t>(n.connection_count + 1u);
            peer->indegree    = static_cast<std::uint16_t>(peer->indegree + 1u);
            break;
        }
    });
}

namespace {

std::uint32_t bfsBounded(const Arena& arena,
                         NeuronHandle start,
                         std::uint16_t max_depth,
                         std::uint16_t cap) {
    if (!arena.alive(start)) return 0;

    std::vector<NeuronHandle> frontier;
    std::vector<NeuronHandle> next_frontier;
    std::vector<NeuronHandle> visited;
    visited.reserve(64);
    frontier.push_back(start);
    visited.push_back(start);

    auto seen = [&](NeuronHandle h) {
        for (auto v : visited) if (v == h) return true;
        return false;
    };

    std::uint32_t reachable = 0;
    for (std::uint16_t depth = 0; depth < max_depth && !frontier.empty(); ++depth) {
        next_frontier.clear();
        for (NeuronHandle h : frontier) {
            const Neuron* n = arena.resolve(h);
            if (!n) continue;
            for (std::uint16_t k = 0; k < n->connection_count; ++k) {
                const NeuronHandle peer = n->connections[k].peer;
                if (!arena.alive(peer)) continue;
                if (seen(peer)) continue;
                visited.push_back(peer);
                next_frontier.push_back(peer);
                ++reachable;
                if (reachable >= cap) return reachable;
            }
        }
        frontier.swap(next_frontier);
    }
    return reachable;
}

}  // namespace

void updateIsolation(Arena& arena, const SimConfig& cfg, Rng& rng, std::uint64_t tick) {
    arena.forEachLive([&](NeuronHandle, Neuron& n) {
        if (n.sensory || n.is_output) {
            n.starvation_ticks = 0;
            n.isolation_ticks  = 0;
            return;
        }
        // Starvation = no edges of either direction touching this neuron.
        if (n.connection_count == 0 && n.indegree == 0) {
            ++n.starvation_ticks;
        } else {
            n.starvation_ticks = 0;
        }
    });

    if (cfg.isolation_bfs_period == 0) return;
    if (tick % cfg.isolation_bfs_period != 0) return;

    std::vector<NeuronHandle> sample;
    sample.reserve(cfg.isolation_bfs_sample);
    arena.sampleLive(cfg.isolation_bfs_sample, rng, sample);

    for (NeuronHandle h : sample) {
        Neuron* n = arena.resolve(h);
        if (!n || n->sensory || n->is_output) continue;
        const std::uint16_t cap = static_cast<std::uint16_t>(cfg.isolation_component_max + 1u);
        const std::uint32_t reach = bfsBounded(arena, h, cfg.isolation_bfs_max_depth, cap);
        if (reach <= cfg.isolation_component_max) {
            ++n->isolation_ticks;
        } else {
            n->isolation_ticks = 0;
        }
    }
}

void movementStep(Arena& arena, const SimConfig& cfg, Rng& rng) {
    std::vector<std::uint32_t> empties;
    empties.reserve(32);

    std::vector<NeuronHandle> to_visit;
    to_visit.reserve(arena.liveCount());
    arena.forEachLive([&](NeuronHandle h, Neuron& n) {
        if (n.sensory || n.is_output) return;
        to_visit.push_back(h);
    });

    for (NeuronHandle h : to_visit) {
        Neuron* n = arena.resolve(h);
        if (!n) continue;
        // Move probability scales by free total-degree budget (so saturated
        // neurons stay put).
        const float total = static_cast<float>(n->connection_count) +
                            static_cast<float>(n->indegree);
        const float frac = total / static_cast<float>(std::max<std::uint16_t>(1, cfg.max_connections));
        const float p_move = std::clamp(1.0f - frac, 0.05f, 0.95f) * cfg.movement_base_rate;
        if (rng.uniform() >= p_move) continue;

        empties.clear();
        arena.emptyNeighbors(h.slot, cfg.movement_max_step, empties);
        if (empties.empty()) continue;
        const std::uint32_t pick = empties[rng.below(static_cast<std::uint32_t>(empties.size()))];
        arena.moveTo(h, pick);
    }
}

void deathPass(Arena& arena, const SimConfig& cfg) {
    std::vector<NeuronHandle> doomed;
    arena.forEachLive([&](NeuronHandle h, Neuron& n) {
        if (n.sensory || n.is_output) return;
        if (n.starvation_ticks > cfg.starvation_tick_threshold
         || n.isolation_ticks  > cfg.isolation_tick_threshold) {
            doomed.push_back(h);
        }
    });
    for (NeuronHandle h : doomed) {
        arena.free(h);
    }
}

void birthPass(Arena& arena, const SimConfig& cfg, Rng& rng) {
    std::vector<std::uint32_t> empties;
    empties.reserve(8);

    // Trigger: parent is at its total-degree cap (in + out == max).
    std::vector<NeuronHandle> parents;
    parents.reserve(64);
    arena.forEachLive([&](NeuronHandle h, Neuron& n) {
        if (atDegreeCap(n, cfg.max_connections)) {
            parents.push_back(h);
        }
    });

    for (NeuronHandle parent_h : parents) {
        if (rng.uniform() >= cfg.birth_probability) continue;
        const Neuron* parent = arena.resolve(parent_h);
        if (!parent) continue;
        if (!atDegreeCap(*parent, cfg.max_connections)) continue;

        empties.clear();
        arena.emptyNeighbors(parent_h.slot, cfg.birth_radius, empties);
        if (empties.empty()) continue;

        const std::uint32_t target = empties[rng.below(static_cast<std::uint32_t>(empties.size()))];
        const NeuronHandle child_h = arena.allocateAt(target);
        if (child_h.isNull()) continue;
        // Child is born empty: giving it a back-edge to a saturated parent
        // would violate the strict total-degree invariant. It will form its
        // own connections through normal attemptConnect on subsequent ticks.
    }
}

}  // namespace nk
