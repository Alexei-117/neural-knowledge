#pragma once

#include <cstdint>

namespace nk {

// xoshiro256++ — small, fast, well-distributed. Deterministic given a seed.
class Rng {
public:
    using result_type = std::uint64_t;

    explicit Rng(std::uint64_t seed) noexcept;

    std::uint64_t next() noexcept;

    // Returns a fork derived from this rng + (phase, tick). The fork is
    // independent so phases run in parallel without sharing the master stream.
    Rng split(std::uint32_t phase, std::uint64_t tick) const noexcept;

    // [0, 1) uniform float.
    float  uniform() noexcept;
    // [lo, hi) inclusive on lo, exclusive on hi. Requires hi > lo.
    std::uint32_t range(std::uint32_t lo, std::uint32_t hi) noexcept;
    std::uint32_t below(std::uint32_t hi) noexcept;  // == range(0, hi)

    // STL-compatible engine interface (for std::shuffle, etc).
    static constexpr std::uint64_t min() noexcept { return 0; }
    static constexpr std::uint64_t max() noexcept { return UINT64_MAX; }
    std::uint64_t operator()() noexcept { return next(); }

private:
    std::uint64_t s_[4]{};

    void seed_with(std::uint64_t seed) noexcept;
};

}  // namespace nk
