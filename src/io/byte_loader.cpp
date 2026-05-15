#include "byte_loader.hpp"

#include <fstream>

namespace nk::io {

std::optional<std::vector<std::byte>> loadBytes(
    const std::filesystem::path& path,
    std::size_t                   max_bytes) {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) return std::nullopt;
    if (sz > max_bytes) return std::nullopt;

    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;

    std::vector<std::byte> buf(static_cast<std::size_t>(sz));
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    if (in.gcount() != static_cast<std::streamsize>(buf.size())) {
        return std::nullopt;
    }
    return buf;
}

}  // namespace nk::io
