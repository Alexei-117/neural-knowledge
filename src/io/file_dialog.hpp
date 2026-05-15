#pragma once

#include <filesystem>
#include <optional>

namespace nk::io {

// Show a native "open file" dialog. Returns the chosen path, or nullopt on
// cancel / unsupported platform.
std::optional<std::filesystem::path> openFileDialog(const char* title = "Open file");

}  // namespace nk::io
