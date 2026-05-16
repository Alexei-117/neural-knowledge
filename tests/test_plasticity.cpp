#include "arena.hpp"
#include "neuron.hpp"
#include "plasticity.hpp"
#include "rng.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>

using namespace nk;

namespace {
SimConfig cfgFor() {
    SimConfig c{};
    c.grid_width = 8;
    c.grid_height = 8;
    c.target_active_neurons = 0;
    c.sensory_band_size = 0;
    c.neighbor_radius = 1;
    c.max_connections = 4;
    c.starvation_tick_threshold = 5;
    c.isolation_tick_threshold = 5;
    c.isolation_bfs_period = 1;
    c.isolation_bfs_sample = 64;
    c.isolation_bfs_max_depth = 4;
    c.isolation_component_max = 2;
    return c;
}
}  // namespace

TEST_CASE("Connection forms at exactly initial strength", "[plasticity]") {
    SimConfig cfg = cfgFor();
    Arena a(cfg);
    Rng r(7);
    // Place two adjacent neurons.
    NeuronHandle h1 = a.allocateAt(9);   // (1,1)
    NeuronHandle h2 = a.allocateAt(10);  // (1,2)
    REQUIRE(a.alive(h1));
    REQUIRE(a.alive(h2));
    attemptConnect(a, cfg, r);
    Neuron* n1 = a.resolve(h1);
    REQUIRE(n1->connection_count >= 1);
    // The connection's strength must be exactly initial_strength.
    bool found = false;
    for (std::uint16_t k = 0; k < n1->connection_count; ++k) {
        if (n1->connections[k].peer == h2) {
            REQUIRE(n1->connections[k].strength == cfg.initial_strength);
            found = true;
        }
    }
    REQUIRE(found);
}

TEST_CASE("Prune removes zero-strength connections", "[plasticity]") {
    SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h1 = a.allocateAt(9);
    NeuronHandle h2 = a.allocateAt(10);
    Neuron* n1 = a.resolve(h1);
    n1->connections[0] = Connection{h2, 0.0f, 0, 0};
    n1->connection_count = 1;
    pruneConnections(a, cfg);
    REQUIRE(n1->connection_count == 0);
}

TEST_CASE("Prune removes dangling-peer connections", "[plasticity]") {
    SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h1 = a.allocateAt(9);
    NeuronHandle h2 = a.allocateAt(10);
    Neuron* n1 = a.resolve(h1);
    n1->connections[0] = Connection{h2, 0.5f, 0, 0};
    n1->connection_count = 1;
    a.free(h2);
    // free already cleared back-edges. Re-add to test prune detection:
    n1 = a.resolve(h1);
    n1->connections[0] = Connection{h2, 0.5f, 0, 0};
    n1->connection_count = 1;
    pruneConnections(a, cfg);
    REQUIRE(n1->connection_count == 0);
}

TEST_CASE("Starvation kills a non-sensory neuron after threshold", "[plasticity]") {
    SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h = a.allocateAt(0);  // not sensory (cfg has band_size=0)
    Neuron* n = a.resolve(h);
    n->starvation_ticks = static_cast<std::uint16_t>(cfg.starvation_tick_threshold + 1);
    deathPass(a, cfg);
    REQUIRE_FALSE(a.alive(h));
}

TEST_CASE("Birth at saturation: empty child appears adjacent to parent",
          "[plasticity]") {
    SimConfig cfg = cfgFor();
    cfg.birth_probability = 1.0f;  // deterministic
    Arena a(cfg);
    Rng r(123);
    NeuronHandle parent_h = a.allocateAt(9);  // (1,1)
    Neuron* parent = a.resolve(parent_h);

    // Manually saturate the parent: max_connections distinct peers, with
    // BOTH parent's connection_count AND each peer's indegree set so the
    // total-degree invariant holds.
    NeuronHandle peers[4];
    for (int i = 0; i < cfg.max_connections; ++i) {
        peers[i] = a.allocateAt(static_cast<std::uint32_t>(20 + i));
    }
    parent = a.resolve(parent_h);
    parent->connection_count = cfg.max_connections;
    for (int i = 0; i < cfg.max_connections; ++i) {
        parent->connections[i] = Connection{peers[i], 0.5f, 0, 0};
        a.resolve(peers[i])->indegree = 1;
    }
    const std::uint32_t before = a.liveCount();
    birthPass(a, cfg, r);
    REQUIRE(a.liveCount() == before + 1);

    // The child must exist adjacent to the parent and start EMPTY — giving
    // it a back-edge would push the saturated parent past max_connections.
    bool found_child = false;
    a.forEachLive([&](NeuronHandle h, const Neuron& n) {
        if (h == parent_h) return;
        const int dr = a.row(h.slot) - a.row(parent_h.slot);
        const int dc = a.col(h.slot) - a.col(parent_h.slot);
        const bool adjacent = std::abs(dr) <= 1 && std::abs(dc) <= 1;
        // Skip the pre-existing peers we placed at slot 20+i.
        if (!adjacent) return;
        if (n.connection_count == 0 && n.indegree == 0) {
            found_child = true;
        }
    });
    REQUIRE(found_child);
    // Parent's bookkeeping is unchanged by birth.
    REQUIRE(a.resolve(parent_h)->connection_count == cfg.max_connections);
    REQUIRE(a.resolve(parent_h)->indegree == 0);
}

TEST_CASE("Movement preserves edge identity via peer notification", "[plasticity]") {
    SimConfig cfg = cfgFor();
    cfg.movement_base_rate = 1.0f;  // always move
    cfg.movement_max_step = 2;
    Arena a(cfg);
    Rng r(42);
    NeuronHandle h1 = a.allocateAt(27);  // (3,3)
    NeuronHandle h2 = a.allocateAt(35);  // (4,3) — adjacent
    Neuron* n1 = a.resolve(h1);
    Neuron* n2 = a.resolve(h2);
    n1->connections[0] = Connection{h2, 0.5f, 0, 0}; n1->connection_count = 1;
    n2->connections[0] = Connection{h1, 0.5f, 0, 0}; n2->connection_count = 1;

    // Run one movement step. h1 has 1 connection (cap is 4), so p_move close to 1.
    movementStep(a, cfg, r);

    // At least one of the two should be valid still, and their connections
    // should resolve to live peers.
    a.forEachLive([&](NeuronHandle h, const Neuron& n) {
        for (std::uint16_t k = 0; k < n.connection_count; ++k) {
            const auto* peer = a.resolve(n.connections[k].peer);
            REQUIRE(peer != nullptr);
            (void)h;
        }
    });
}
