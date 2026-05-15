#pragma once

#include <cstddef>
#include <variant>
#include <vector>

namespace nk {

struct CmdPause {};
struct CmdResume {};
struct CmdStep {};
struct CmdSetTickRate { float hz; };
struct CmdLoadInput   { std::vector<std::byte> bytes; };
struct CmdReset {};

using Command = std::variant<
    CmdPause,
    CmdResume,
    CmdStep,
    CmdSetTickRate,
    CmdLoadInput,
    CmdReset
>;

}  // namespace nk
