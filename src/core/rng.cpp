#include "rng.hpp"

#include <bit>
#include <cstdint>

namespace nk {

namespace {

inline std::uint64_t splitmix64(std::uint64_t& x) noexcept {
    x += 0x9E3779B97F4A7C15ull;
    std::uint64_t z = x;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

inline std::uint64_t rotl(std::uint64_t x, int k) noexcept {
    return std::rotl(x, k);
}

}  // namespace

void Rng::seed_with(std::uint64_t seed) noexcept {
    std::uint64_t sm = seed;
    s_[0] = splitmix64(sm);
    s_[1] = splitmix64(sm);
    s_[2] = splitmix64(sm);
    s_[3] = splitmix64(sm);
}

Rng::Rng(std::uint64_t seed) noexcept {
    seed_with(seed ? seed : 0xC0FFEEull);
}

std::uint64_t Rng::next() noexcept {
    const std::uint64_t result = rotl(s_[0] + s_[3], 23) + s_[0];
    const std::uint64_t t      = s_[1] << 17;
    s_[2] ^= s_[0];
    s_[3] ^= s_[1];
    s_[1] ^= s_[2];
    s_[0] ^= s_[3];
    s_[2] ^= t;
    s_[3] = rotl(s_[3], 45);
    return result;
}

Rng Rng::split(std::uint32_t phase, std::uint64_t tick) const noexcept {
    // Derive a new seed by mixing the current state with the phase/tick.
    // splitmix64 over the combination keeps streams well separated.
    std::uint64_t mix = s_[0] ^ (s_[1] + 0xD2B74407B1CE6E93ull);
    mix ^= (static_cast<std::uint64_t>(phase) * 0x9E3779B97F4A7C15ull);
    mix ^= tick;
    return Rng{splitmix64(mix)};
}

float Rng::uniform() noexcept {
    // High 24 bits of a 64-bit draw into [0, 1).
    return static_cast<float>(next() >> 40) * (1.0f / 16777216.0f);
}

std::uint32_t Rng::below(std::uint32_t hi) noexcept {
    if (hi == 0) return 0;
    return static_cast<std::uint32_t>(next() % hi);
}

std::uint32_t Rng::range(std::uint32_t lo, std::uint32_t hi) noexcept {
    return lo + below(hi - lo);
}

}  // namespace nk
