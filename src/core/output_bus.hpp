#pragma once

#include <neural_knowledge/sim_config.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace nk {

class Arena;

// Polls the output band each tick. When an output neuron is above
// fire_threshold and out of cooldown, it emits its mapped character into a
// scrolling line buffer.
class OutputBus {
public:
    explicit OutputBus(const SimConfig& cfg);

    // Called once per tick AFTER activations are computed and BEFORE the
    // swap. `tick` is the tick we just finished computing.
    void poll(const Arena& arena, const SimConfig& cfg, std::uint64_t tick);

    // Reset to empty state (called on CmdReset and when the band is resized).
    void clear();
    void resize(const SimConfig& cfg);

    const std::deque<std::string>& lines() const noexcept { return lines_; }
    const std::string&             currentLine() const noexcept { return current_; }
    const std::vector<std::byte>&  history() const noexcept { return history_; }

private:
    std::vector<std::uint64_t> cooldown_until_;
    std::deque<std::string>    lines_;
    std::string                current_;
    std::vector<std::byte>     history_;
};

}  // namespace nk
