#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

namespace nk::io {

// Load a file as raw bytes. Returns nullopt on I/O error or oversize.
// `max_bytes` caps how much is read (default 16 MB).
std::optional<std::vector<std::byte>> loadBytes(
    const std::filesystem::path& path,
    std::size_t                   max_bytes = 16ull * 1024ull * 1024ull);

}  // namespace nk::io
