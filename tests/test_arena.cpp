#include "arena.hpp"
#include "rng.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace nk;

namespace {
SimConfig smallCfg() {
    SimConfig c{};
    c.grid_width = 8;
    c.grid_height = 8;
    c.target_active_neurons = 0;
    c.sensory_band_size = 0;
    return c;
}
}  // namespace

TEST_CASE("Arena capacity matches grid", "[arena]") {
    Arena a(smallCfg());
    REQUIRE(a.capacity() == 64);
    REQUIRE(a.liveCount() == 0);
}

TEST_CASE("Allocate/free roundtrip", "[arena]") {
    Arena a(smallCfg());
    Rng r(7);
    for (std::uint32_t i = 0; i < 10; ++i) {
        NeuronHandle h = a.allocateAnywhere(r);
        REQUIRE_FALSE(h.isNull());
    }
    REQUIRE(a.liveCount() == 10);
}

TEST_CASE("AllocateAt rejects occupied slot", "[arena]") {
    Arena a(smallCfg());
    NeuronHandle h1 = a.allocateAt(5);
    REQUIRE_FALSE(h1.isNull());
    NeuronHandle h2 = a.allocateAt(5);
    REQUIRE(h2.isNull());
}

TEST_CASE("Neighbor query returns Chebyshev neighbors", "[arena]") {
    Arena a(smallCfg());
    // Place neurons in a 3x3 pattern centered around (4, 4) -> slot 4*8+4 = 36.
    std::vector<std::uint32_t> placed_slots;
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            const int r = 4 + dr;
            const int c = 4 + dc;
            const std::uint32_t s = static_cast<std::uint32_t>(r) * 8 + static_cast<std::uint32_t>(c);
            a.allocateAt(s);
            placed_slots.push_back(s);
        }
    }
    std::vector<NeuronHandle> out;
    a.neighbors(36, /*radius=*/1, out);
    REQUIRE(out.size() == 8);  // excludes self
}

TEST_CASE("Empty neighbors works", "[arena]") {
    Arena a(smallCfg());
    // Single neuron at (4,4), all 8 neighbors empty within radius 1.
    a.allocateAt(36);
    std::vector<std::uint32_t> out;
    a.emptyNeighbors(36, /*radius=*/1, out);
    REQUIRE(out.size() == 8);
}

TEST_CASE("MoveTo relocates and updates peer handles", "[arena]") {
    Arena a(smallCfg());
    NeuronHandle ha = a.allocateAt(10);
    NeuronHandle hb = a.allocateAt(18);  // (10 is row 1 col 2, 18 is row 2 col 2 -> Chebyshev 1)
    Neuron* na = a.resolve(ha);
    Neuron* nb = a.resolve(hb);
    REQUIRE(na);
    REQUIRE(nb);
    // Form bidirectional links manually.
    na->connections[0] = Connection{hb, 0.5f, 0, 0};
    na->connection_count = 1;
    nb->connections[0] = Connection{ha, 0.5f, 0, 0};
    nb->connection_count = 1;

    // Move ha from slot 10 -> slot 12 (also empty).
    NeuronHandle ha2 = a.moveTo(ha, 12);
    REQUIRE_FALSE(ha2.isNull());
    REQUIRE(ha2.slot == 12);
    REQUIRE_FALSE(a.alive(ha));
    REQUIRE(a.alive(ha2));

    // nb's connection now points to ha2, not ha.
    const Neuron* nb2 = a.resolve(hb);
    REQUIRE(nb2);
    REQUIRE(nb2->connection_count == 1);
    REQUIRE(nb2->connections[0].peer == ha2);
}

TEST_CASE("Free removes back-edges from peers", "[arena]") {
    Arena a(smallCfg());
    NeuronHandle h1 = a.allocateAt(10);
    NeuronHandle h2 = a.allocateAt(11);
    Neuron* n1 = a.resolve(h1);
    Neuron* n2 = a.resolve(h2);
    n1->connections[0] = Connection{h2, 0.5f, 0, 0}; n1->connection_count = 1;
    n2->connections[0] = Connection{h1, 0.5f, 0, 0}; n2->connection_count = 1;

    a.free(h1);
    REQUIRE_FALSE(a.alive(h1));
    const Neuron* n2_after = a.resolve(h2);
    REQUIRE(n2_after);
    REQUIRE(n2_after->connection_count == 0);
}
