#pragma once

#include <neural_knowledge/sim_config.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>

namespace nk {

class Arena;

class InputBus {
public:
    explicit InputBus(const SimConfig& cfg);

    // Append bytes to the input ring. Thread-safe wrt other feed() calls is
    // NOT guaranteed; the Simulator serializes feed() through its command
    // queue.
    void feed(std::span<const std::byte> bytes);

    // Pop up to cfg.input_bytes_per_tick bytes and write them into the
    // sensory band of the arena.
    void inject(Arena& arena, const SimConfig& cfg);

    // For tests/resets.
    void clear() noexcept;
    std::size_t pendingBytes() const noexcept { return ring_.size(); }
    std::uint64_t streamOffset() const noexcept { return cursor_; }

private:
    std::deque<std::byte> ring_;
    std::uint64_t         cursor_ = 0;  // monotonic stream offset
};

}  // namespace nk
