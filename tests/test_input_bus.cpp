#include "arena.hpp"
#include "input_bus.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>

using namespace nk;

namespace {
SimConfig cfgFor() {
    SimConfig c{};
    c.grid_width = 8;
    c.grid_height = 8;
    c.target_active_neurons = 0;
    c.sensory_band_size = 4;
    c.input_bytes_per_tick = 4;
    return c;
}
}  // namespace

TEST_CASE("Bytes excite sensory slots with value/255", "[input]") {
    const SimConfig cfg = cfgFor();
    Arena a(cfg);
    // Pre-allocate sensory slots [0..3] explicitly.
    for (std::uint32_t i = 0; i < cfg.sensory_band_size; ++i) {
        NeuronHandle h = a.allocateAt(i);
        a.resolve(h)->sensory = true;
    }
    InputBus bus(cfg);

    std::array<std::byte, 4> bytes = {
        std::byte{0}, std::byte{255}, std::byte{128}, std::byte{64}
    };
    bus.feed(std::span<const std::byte>(bytes));
    bus.inject(a, cfg);

    REQUIRE(a.resolve(NeuronHandle{0, 1})->activation == 0.0f);
    REQUIRE(a.resolve(a.handleAt(1))->activation == 1.0f);
    REQUIRE(a.resolve(a.handleAt(2))->activation > 0.49f);
    REQUIRE(a.resolve(a.handleAt(2))->activation < 0.51f);
    REQUIRE(a.resolve(a.handleAt(3))->activation > 0.24f);
    REQUIRE(a.resolve(a.handleAt(3))->activation < 0.26f);
}

TEST_CASE("Empty input is a no-op", "[input]") {
    const SimConfig cfg = cfgFor();
    Arena a(cfg);
    for (std::uint32_t i = 0; i < cfg.sensory_band_size; ++i) {
        a.allocateAt(i);
    }
    InputBus bus(cfg);
    bus.inject(a, cfg);  // no bytes
    REQUIRE(bus.pendingBytes() == 0);
}
