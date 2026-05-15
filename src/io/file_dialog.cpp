#include "file_dialog.hpp"

#include <nfd.h>

namespace nk::io {

namespace {

struct NfdGuard {
    bool ok;
    NfdGuard() : ok(NFD_Init() == NFD_OKAY) {}
    ~NfdGuard() { if (ok) NFD_Quit(); }
};

}  // namespace

std::optional<std::filesystem::path> openFileDialog(const char* /*title*/) {
    NfdGuard guard;
    if (!guard.ok) return std::nullopt;

    nfdchar_t* out_path = nullptr;
    const nfdresult_t r = NFD_OpenDialog(&out_path, nullptr, 0, nullptr);
    if (r != NFD_OKAY || !out_path) return std::nullopt;

    std::filesystem::path p{reinterpret_cast<const char8_t*>(out_path)};
    NFD_FreePath(out_path);
    return p;
}

}  // namespace nk::io
