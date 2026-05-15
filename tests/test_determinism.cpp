#include "simulator.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <span>
#include <vector>

using namespace nk;

namespace {
SimConfig cfgFor() {
    SimConfig c{};
    c.grid_width = 20;
    c.grid_height = 20;
    c.target_active_neurons = 60;
    c.sensory_band_size = 16;
    c.max_connections = 8;
    c.input_bytes_per_tick = 16;
    c.worker_threads = 1;
    c.seed = 0xABCDull;
    c.deterministic = true;
    return c;
}

std::vector<std::byte> repeatingBytes(std::size_t n) {
    std::vector<std::byte> bytes;
    bytes.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        bytes.push_back(static_cast<std::byte>(static_cast<unsigned>(i * 31u) & 0xFFu));
    }
    return bytes;
}
}  // namespace

TEST_CASE("Deterministic step sequence under same seed + input", "[determinism]") {
    const SimConfig cfg = cfgFor();
    Simulator a(cfg);
    Simulator b(cfg);

    const auto data = repeatingBytes(2048);
    a.feed(std::span<const std::byte>(data));
    b.feed(std::span<const std::byte>(data));

    // Headless: step() drains the command queue, so the byte stream lands
    // in the input bus on the first call. Both sims advance lock-step.
    for (int i = 0; i < 200; ++i) {
        a.step();
        b.step();
    }

    auto sa = a.snapshot();
    auto sb = b.snapshot();
    REQUIRE(sa);
    REQUIRE(sb);
    REQUIRE(sa->stats.live_neurons == sb->stats.live_neurons);
    REQUIRE(sa->stats.edge_count   == sb->stats.edge_count);
    REQUIRE(sa->stats.largest_cc   == sb->stats.largest_cc);
    REQUIRE(std::abs(sa->stats.mean_strength - sb->stats.mean_strength) < 1e-4f);

    // Cross-check the edge list itself.
    REQUIRE(sa->edges.size() == sb->edges.size());
    for (std::size_t i = 0; i < sa->edges.size(); ++i) {
        REQUIRE(sa->edges[i].from_slot == sb->edges[i].from_slot);
        REQUIRE(sa->edges[i].to_slot   == sb->edges[i].to_slot);
        REQUIRE(std::abs(sa->edges[i].strength - sb->edges[i].strength) < 1e-5f);
    }
}
