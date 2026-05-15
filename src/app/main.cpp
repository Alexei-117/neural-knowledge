#include "app.hpp"

#include "byte_loader.hpp"
#include "simulator.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <cstdio>
#include <filesystem>
#include <string>
#include <span>
#include <vector>

namespace {

std::filesystem::path findSeed(const std::filesystem::path& exe_dir) {
    // Walk up to a few parent directories looking for data/samples/seed.txt.
    std::filesystem::path p = exe_dir;
    for (int i = 0; i < 6; ++i) {
        const auto candidate = p / "data" / "samples" / "seed.txt";
        if (std::filesystem::exists(candidate)) return candidate;
        if (!p.has_parent_path()) break;
        p = p.parent_path();
    }
    return {};
}

}  // namespace

int main(int argc, char** argv) {
    nk::SimConfig cfg{};  // defaults from the plan

    nk::Simulator sim(cfg);

    // Auto-load the bundled seed if we can locate it.
    const std::filesystem::path exe_dir =
        (argc > 0) ? std::filesystem::path(argv[0]).parent_path()
                   : std::filesystem::current_path();
    const auto seed_path = findSeed(exe_dir);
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
