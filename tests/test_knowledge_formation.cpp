#include "simulator.hpp"

#include <neural_knowledge/sim_config.hpp>
#include <neural_knowledge/snapshot.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <span>
#include <vector>

using namespace nk;

namespace {
SimConfig cfgFor() {
    SimConfig c{};
    c.grid_width = 32;
    c.grid_height = 32;
    c.target_active_neurons = 250;
    c.sensory_band_size = 32;
    c.max_connections = 8;
    c.input_bytes_per_tick = 32;
    c.neighbor_radius = 2;
    c.movement_base_rate = 0.05f;
    c.hebbian_eta = 0.04f;
    c.fire_threshold = 0.2f;
    c.starvation_tick_threshold = 400;
    c.isolation_tick_threshold = 400;
    c.seed = 0x5EEDull;
    return c;
}

// 16-byte repeating pattern with internal structure (alternating high/low).
std::vector<std::byte> patterned(std::size_t total) {
    std::vector<std::byte> bytes;
    bytes.reserve(total);
    for (std::size_t i = 0; i < total; ++i) {
        const unsigned v = (i % 16 < 8) ? 240u : 16u;
        bytes.push_back(static_cast<std::byte>(v));
    }
    return bytes;
}
}  // namespace

// Falsifier: after extended exposure to a structured byte stream, the network
// should organize into at least one non-trivial connected component.
TEST_CASE("Structured input produces a non-trivial connected component",
          "[knowledge-formation][.slow]") {
    const SimConfig cfg = cfgFor();
    Simulator sim(cfg);

    const auto data = patterned(2048);
    sim.feed(std::span<const std::byte>(data));

    // Stream more bytes throughout — the worker drains the queue each tick.
    // In headless mode we feed all at once; the bus will hand out 32 bytes/tick.
    constexpr int kTicks = 4000;
    for (int t = 0; t < kTicks; ++t) {
        if (t % 200 == 0) {
            // Top up the input ring periodically so it doesn't run dry.
            sim.feed(std::span<const std::byte>(data));
        }
        sim.step();
    }

    auto snap = sim.snapshot();
    REQUIRE(snap);
    INFO("live=" << snap->stats.live_neurons
         << " edges=" << snap->stats.edge_count
         << " mean=" << snap->stats.mean_strength
         << " largest_cc=" << snap->stats.largest_cc);

    // Soft contract: a connected component larger than a trivial pair must
    // exist, and the edge population must be non-empty.
    REQUIRE(snap->stats.edge_count > 0);
    REQUIRE(snap->stats.largest_cc >= 4);
}
