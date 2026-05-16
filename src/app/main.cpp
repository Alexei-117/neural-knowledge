#include "app.hpp"

#include "byte_loader.hpp"
#include "config_loader.hpp"
#include "simulator.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <cstdio>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

// Walk up to `kMaxLevels` parent directories from `start`, looking for
// `<level>/<relative>`. Returns the match closest to the root (i.e. the
// source-tree copy beats a bundled copy sitting next to the executable).
// Returns an empty path if nothing matched at any level.
std::filesystem::path findUp(const std::filesystem::path& start,
                             const std::filesystem::path& relative) {
    constexpr int kMaxLevels = 8;
    std::error_code ec;
    std::filesystem::path p = std::filesystem::absolute(start, ec);
    if (ec || p.empty()) p = start;

    std::filesystem::path best;
    for (int i = 0; i < kMaxLevels; ++i) {
        const auto candidate = p / relative;
        if (std::filesystem::exists(candidate)) {
            best = candidate;
        }
        if (!p.has_parent_path()) break;
        const auto parent = p.parent_path();
        if (parent == p) break;
        p = parent;
    }
    return best;
}

void logConfig(const nk::SimConfig& c) {
    std::fprintf(stdout,
        "SimConfig in use:\n"
        "  grid                 = %u x %u  (arena_capacity=%u)\n"
        "  target_active        = %u\n"
        "  max_connections      = %u\n"
        "  neighbor_radius      = %u\n"
        "  initial_strength     = %.3f\n"
        "  hebbian_eta          = %.4f\n"
        "  hebbian_decay        = %.4f\n"
        "  fire_threshold       = %.3f\n"
        "  strength_prune_eps   = %.4f\n"
        "  propagation_gain     = %.3f\n"
        "  activation_decay     = %.3f\n"
        "  isolation_thresh     = %u   starvation_thresh = %u\n"
        "  isolation_component_max = %u   bfs period/sample/depth = %u/%u/%u\n"
        "  movement_base_rate   = %.3f   movement_max_step = %u\n"
        "  birth_probability    = %.3f   birth_radius      = %u\n"
        "  sensory_band_size    = %u    input_bytes_per_tick = %u\n"
        "  worker_threads       = %u    seed = %llu   deterministic = %d\n",
        c.grid_width, c.grid_height, c.arena_capacity(),
        c.target_active_neurons,
        static_cast<unsigned>(c.max_connections),
        static_cast<unsigned>(c.neighbor_radius),
        static_cast<double>(c.initial_strength),
        static_cast<double>(c.hebbian_eta),
        static_cast<double>(c.hebbian_decay),
        static_cast<double>(c.fire_threshold),
        static_cast<double>(c.strength_prune_eps),
        static_cast<double>(c.propagation_gain),
        static_cast<double>(c.activation_decay),
        static_cast<unsigned>(c.isolation_tick_threshold),
        static_cast<unsigned>(c.starvation_tick_threshold),
        static_cast<unsigned>(c.isolation_component_max),
        static_cast<unsigned>(c.isolation_bfs_period),
        static_cast<unsigned>(c.isolation_bfs_sample),
        static_cast<unsigned>(c.isolation_bfs_max_depth),
        static_cast<double>(c.movement_base_rate),
        static_cast<unsigned>(c.movement_max_step),
        static_cast<double>(c.birth_probability),
        static_cast<unsigned>(c.birth_radius),
        c.sensory_band_size, c.input_bytes_per_tick,
        c.worker_threads,
        static_cast<unsigned long long>(c.seed),
        c.deterministic ? 1 : 0);
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char** argv) {
    std::filesystem::path explicit_config;
    std::string           profile_name;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--config" && i + 1 < argc) {
            explicit_config = argv[++i];
        } else if (arg == "--profile" && i + 1 < argc) {
            profile_name = argv[++i];
        } else if (arg == "-h" || arg == "--help") {
            std::fprintf(stdout,
                "neural-knowledge [--config <path-to-json>] "
                "[--profile <default|dense|frugal|chaotic|stable>]\n"
                "  --config  use a specific JSON file\n"
                "  --profile use config/profiles/<name>.json\n");
            return 0;
        }
    }

    const std::filesystem::path exe_dir =
        (argc > 0) ? std::filesystem::path(argv[0]).parent_path()
                   : std::filesystem::current_path();

    nk::SimConfig cfg{};
    std::filesystem::path config_path = explicit_config;
    if (config_path.empty() && !profile_name.empty()) {
        config_path = findUp(exe_dir,
            std::filesystem::path("config") / "profiles" /
            (profile_name + ".json"));
        if (config_path.empty()) {
            std::fprintf(stdout, "Profile '%s' not found near %s\n",
                         profile_name.c_str(), exe_dir.string().c_str());
        }
    }
    if (config_path.empty()) {
        config_path = findUp(exe_dir,
                             std::filesystem::path("config") / "sim_config.json");
    }
    if (!config_path.empty()) {
        if (auto loaded = nk::io::loadSimConfig(config_path)) {
            cfg = *loaded;
            std::fprintf(stdout, "Loaded SimConfig from %s\n",
                         config_path.string().c_str());
        } else {
            std::fprintf(stdout,
                "Failed to load config from %s; using defaults.\n",
                config_path.string().c_str());
        }
    } else {
        std::fprintf(stdout, "No config file found; using built-in defaults.\n");
    }
    logConfig(cfg);

    nk::Simulator sim(cfg);

    const auto seed_path = findUp(exe_dir,
        std::filesystem::path("data") / "samples" / "seed.txt");
    if (!seed_path.empty()) {
        if (auto bytes = nk::io::loadBytes(seed_path)) {
            std::fprintf(stdout, "Auto-loaded seed: %s (%zu bytes)\n",
                         seed_path.string().c_str(), bytes->size());
            sim.feed(std::span<const std::byte>(*bytes));
        }
    } else {
        std::fprintf(stdout, "No seed found near %s; starting cold.\n",
                     exe_dir.string().c_str());
    }

    sim.start();
    const int rc = nk::viz::runApp(sim);
    sim.stop();
    return rc;
}
