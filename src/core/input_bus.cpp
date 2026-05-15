#include "input_bus.hpp"

#include "arena.hpp"
#include "neuron.hpp"

#include <algorithm>

namespace nk {

InputBus::InputBus(const SimConfig& /*cfg*/) {}

void InputBus::feed(std::span<const std::byte> bytes) {
    ring_.insert(ring_.end(), bytes.begin(), bytes.end());
}

void InputBus::clear() noexcept {
    ring_.clear();
}

void InputBus::inject(Arena& arena, const SimConfig& cfg) {
    if (ring_.empty() || cfg.sensory_band_size == 0) return;

    std::uint32_t to_consume = cfg.input_bytes_per_tick;
    if (ring_.size() < to_consume) {
        to_consume = static_cast<std::uint32_t>(ring_.size());
    }

    for (std::uint32_t i = 0; i < to_consume; ++i) {
        const std::byte b = ring_.front();
        ring_.pop_front();

        const std::uint32_t slot = static_cast<std::uint32_t>(cursor_ % cfg.sensory_band_size);
        ++cursor_;

        const NeuronHandle h = arena.handleAt(slot);
        if (h.isNull()) continue;
        Neuron* n = arena.resolve(h);
        if (!n) continue;
        const float v = static_cast<float>(static_cast<unsigned>(b)) / 255.0f;
        n->activation = std::max(n->activation, v);
    }
}

}  // namespace nk
