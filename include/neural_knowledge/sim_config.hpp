#pragma once

#include <cstdint>

namespace nk {

struct SimConfig {
    // ---- Topology ----------------------------------------------------------
    std::uint32_t grid_width             = 100;
    std::uint32_t grid_height            = 100;   // arena_capacity = w * h
    std::uint32_t target_active_neurons  = 2000;
    std::uint16_t max_connections        = 16;
    std::uint16_t neighbor_radius        = 2;     // Chebyshev cells

    // ---- Connection dynamics ----------------------------------------------
    float initial_strength        = 0.10f;
    float hebbian_eta             = 0.02f;
    float hebbian_decay           = 0.001f;
    float fire_threshold          = 0.30f;
    float strength_prune_eps      = 1e-3f;

    // ---- Excitation --------------------------------------------------------
    float propagation_gain        = 0.6f;
    float activation_decay        = 0.90f;

    // ---- Plasticity timers ------------------------------------------------
    std::uint16_t isolation_tick_threshold  = 200;
    std::uint16_t starvation_tick_threshold = 150;
    std::uint16_t isolation_component_max   = 4;
    std::uint16_t isolation_bfs_period      = 32;
    std::uint16_t isolation_bfs_sample      = 64;
    std::uint16_t isolation_bfs_max_depth   = 4;

    // ---- Movement / birth -------------------------------------------------
    float         movement_base_rate   = 0.05f;
    std::uint16_t movement_max_step    = 3;       // discrete cells
    float         birth_probability    = 0.25f;
    std::uint16_t birth_radius         = 1;       // adjacent Moore

    // ---- Input pipeline ---------------------------------------------------
    std::uint32_t sensory_band_size    = 256;     // first N slots reserved
    std::uint32_t input_bytes_per_tick = 64;

    // ---- Threading / determinism ------------------------------------------
    std::uint32_t worker_threads = 4;
    std::uint64_t seed           = 0xC0FFEEull;
    bool          deterministic  = true;

    constexpr std::uint32_t arena_capacity() const noexcept {
        return grid_width * grid_height;
    }
};

}  // namespace nk
