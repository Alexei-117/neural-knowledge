#pragma once

#include <neural_knowledge/sim_config.hpp>

#include <filesystem>
#include <optional>

namespace nk::io {

// Load a SimConfig from a JSON file. Missing fields keep their default
// values (per SimConfig in-class initializers). Returns nullopt only if the
// file can't be opened or the top-level JSON can't be parsed; type errors on
// individual fields are reported to stderr and the field is left at default.
std::optional<SimConfig> loadSimConfig(const std::filesystem::path& path);

}  // namespace nk::io
