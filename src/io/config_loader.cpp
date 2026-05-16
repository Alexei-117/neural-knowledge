#include "config_loader.hpp"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <fstream>

namespace nk::io {

namespace {

template <class T>
void readField(const nlohmann::json& j, const char* key, T& out) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return;
    try {
        out = it->get<T>();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "config: field '%s' wrong type / out of range: %s\n",
                     key, e.what());
    }
}

}  // namespace

std::optional<SimConfig> loadSimConfig(const std::filesystem::path& path) {
    std::ifstream f(path);
    if (!f) {
        std::fprintf(stderr, "config: cannot open '%s'\n", path.string().c_str());
        return std::nullopt;
    }
    nlohmann::json j;
    try {
        f >> j;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "config: parse error in '%s': %s\n",
                     path.string().c_str(), e.what());
        return std::nullopt;
    }
    if (!j.is_object()) {
        std::fprintf(stderr, "config: top-level JSON must be an object\n");
        return std::nullopt;
    }

    SimConfig c{};

    // Topology
    readField(j, "grid_width",                c.grid_width);
    readField(j, "grid_height",               c.grid_height);
    readField(j, "target_active_neurons",     c.target_active_neurons);
    readField(j, "max_connections",           c.max_connections);
    readField(j, "neighbor_radius",           c.neighbor_radius);
    // Connection dynamics
    readField(j, "initial_strength",          c.initial_strength);
    readField(j, "hebbian_eta",               c.hebbian_eta);
    readField(j, "hebbian_decay",             c.hebbian_decay);
    readField(j, "fire_threshold",            c.fire_threshold);
    readField(j, "strength_prune_eps",        c.strength_prune_eps);
    // Excitation
    readField(j, "propagation_gain",          c.propagation_gain);
    readField(j, "activation_decay",          c.activation_decay);
    // Plasticity timers
    readField(j, "isolation_tick_threshold",  c.isolation_tick_threshold);
    readField(j, "starvation_tick_threshold", c.starvation_tick_threshold);
    readField(j, "isolation_component_max",   c.isolation_component_max);
    readField(j, "isolation_bfs_period",      c.isolation_bfs_period);
    readField(j, "isolation_bfs_sample",      c.isolation_bfs_sample);
    readField(j, "isolation_bfs_max_depth",   c.isolation_bfs_max_depth);
    // Movement / birth
    readField(j, "movement_base_rate",        c.movement_base_rate);
    readField(j, "movement_max_step",         c.movement_max_step);
    readField(j, "birth_probability",         c.birth_probability);
    readField(j, "birth_radius",              c.birth_radius);
    // Input
    readField(j, "sensory_band_size",         c.sensory_band_size);
    readField(j, "input_bytes_per_tick",      c.input_bytes_per_tick);
    // Output
    readField(j, "output_band_size",          c.output_band_size);
    readField(j, "output_fire_threshold",     c.output_fire_threshold);
    readField(j, "output_cooldown_ticks",     c.output_cooldown_ticks);
    readField(j, "output_char_offset",        c.output_char_offset);
    readField(j, "output_line_width",         c.output_line_width);
    readField(j, "output_max_lines",          c.output_max_lines);
    // Threading / determinism
    readField(j, "worker_threads",            c.worker_threads);
    readField(j, "seed",                      c.seed);
    readField(j, "deterministic",             c.deterministic);

    // Validate the few constraints the rest of the sim relies on.
    if (c.max_connections > 32) {
        std::fprintf(stderr,
            "config: max_connections (%u) clamped to 32 (kMaxConnHard)\n",
            static_cast<unsigned>(c.max_connections));
        c.max_connections = 32;
    }
    if (c.grid_width == 0 || c.grid_height == 0) {
        std::fprintf(stderr, "config: grid dimensions must be > 0\n");
        return std::nullopt;
    }

    return c;
}

}  // namespace nk::io
