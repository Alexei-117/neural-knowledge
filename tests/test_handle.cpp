#include "arena.hpp"
#include "rng.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <catch2/catch_test_macros.hpp>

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

TEST_CASE("Null handle does not resolve", "[handle]") {
    Arena a(smallCfg());
    NeuronHandle nul{};
    REQUIRE(nul.isNull());
    REQUIRE_FALSE(a.alive(nul));
    REQUIRE(a.resolve(nul) == nullptr);
}

TEST_CASE("Stale handle returns null after free", "[handle]") {
    Arena a(smallCfg());
    Rng rng(1234);
    NeuronHandle h = a.allocateAnywhere(rng);
    REQUIRE_FALSE(h.isNull());
    REQUIRE(a.alive(h));
    a.free(h);
    REQUIRE_FALSE(a.alive(h));
    REQUIRE(a.resolve(h) == nullptr);
}

TEST_CASE("Generation bump invalidates exactly the freed slot", "[handle]") {
    Arena a(smallCfg());
    Rng rng(1234);
    NeuronHandle h1 = a.allocateAt(3);
    REQUIRE_FALSE(h1.isNull());
    REQUIRE(h1.slot == 3);
    a.free(h1);
    NeuronHandle h2 = a.allocateAt(3);
    REQUIRE_FALSE(h2.isNull());
    REQUIRE(h2.slot == 3);
    REQUIRE(h2.generation != h1.generation);
    REQUIRE_FALSE(a.alive(h1));
    REQUIRE(a.alive(h2));
}
