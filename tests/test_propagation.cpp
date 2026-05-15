#include "arena.hpp"
#include "neuron.hpp"
#include "propagation.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace nk;

namespace {
SimConfig cfgFor() {
    SimConfig c{};
    c.grid_width = 4;
    c.grid_height = 4;
    c.target_active_neurons = 0;
    c.sensory_band_size = 0;
    return c;
}
}  // namespace

TEST_CASE("Co-firing reinforces edge toward 1.0", "[hebbian]") {
    const SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h1 = a.allocateAt(0);
    NeuronHandle h2 = a.allocateAt(1);
    Neuron* n1 = a.resolve(h1);
    Neuron* n2 = a.resolve(h2);
    n1->connections[0] = Connection{h2, 0.10f, 0, 0};
    n1->connection_count = 1;
    // Strong, sustained firing in both neurons.
    for (int i = 0; i < 200; ++i) {
        n1->activation = 0.9f;
        n2->activation = 0.9f;
        hebbianUpdate(a, cfg);
    }
    REQUIRE(n1->connections[0].strength > 0.9f);
}

TEST_CASE("Idle edge decays toward zero", "[hebbian]") {
    const SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h1 = a.allocateAt(0);
    NeuronHandle h2 = a.allocateAt(1);
    Neuron* n1 = a.resolve(h1);
    Neuron* n2 = a.resolve(h2);
    (void)n2;
    n1->connections[0] = Connection{h2, 0.5f, 0, 0};
    n1->connection_count = 1;
    // Both quiet -> hebbian_decay drains strength.
    for (int i = 0; i < 1000; ++i) {
        n1->activation = 0.0f;
        a.resolve(h2)->activation = 0.0f;
        hebbianUpdate(a, cfg);
    }
    REQUIRE(n1->connections[0].strength <= 0.0f + 1e-5f);
}

TEST_CASE("Propagate distributes activation through edges", "[propagation]") {
    const SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h1 = a.allocateAt(0);
    NeuronHandle h2 = a.allocateAt(1);
    Neuron* n1 = a.resolve(h1);
    n1->activation = 1.0f;
    n1->connections[0] = Connection{h2, 0.8f, 0, 0};
    n1->connection_count = 1;

    propagate(a, cfg);
    Neuron* n2 = a.resolve(h2);
    // Expect next_activation == gain * 1.0 * 0.8 == 0.48 (saturating clamp).
    REQUIRE(n2->next_activation > 0.47f);
    REQUIRE(n2->next_activation < 0.49f);
}

TEST_CASE("Propagate clears connection whose peer died", "[propagation]") {
    const SimConfig cfg = cfgFor();
    Arena a(cfg);
    NeuronHandle h1 = a.allocateAt(0);
    NeuronHandle h2 = a.allocateAt(1);
    Neuron* n1 = a.resolve(h1);
    n1->connections[0] = Connection{h2, 0.5f, 0, 0};
    n1->connection_count = 1;
    a.free(h2);
    n1 = a.resolve(h1);  // refresh

    // h2 is dead — free already removed back-edges (n1 had a back-edge),
    // but in this construction we set n1->h2 manually. Re-set it because free
    // removed it.
    n1->connections[0] = Connection{h2, 0.5f, 0, 0};
    n1->connection_count = 1;
    n1->activation = 1.0f;

    propagate(a, cfg);

    REQUIRE(n1->connections[0].strength == 0.0f);
}
