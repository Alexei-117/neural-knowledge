#include "output_bus.hpp"

#include "arena.hpp"
#include "neuron.hpp"

#include <algorithm>

namespace nk {

OutputBus::OutputBus(const SimConfig& cfg)
    : cooldown_until_(cfg.output_band_size, 0) {}

void OutputBus::clear() {
    std::fill(cooldown_until_.begin(), cooldown_until_.end(), 0);
    lines_.clear();
    current_.clear();
    history_.clear();
}

void OutputBus::resize(const SimConfig& cfg) {
    cooldown_until_.assign(cfg.output_band_size, 0);
    lines_.clear();
    current_.clear();
    history_.clear();
}

void OutputBus::poll(const Arena& arena, const SimConfig& cfg, std::uint64_t tick) {
    if (cfg.output_band_size == 0) return;
    if (cfg.arena_capacity() < cfg.output_band_size) return;
    if (cooldown_until_.size() != cfg.output_band_size) {
        cooldown_until_.assign(cfg.output_band_size, 0);
    }

    const std::uint32_t start = cfg.arena_capacity() - cfg.output_band_size;

    for (std::uint32_t i = 0; i < cfg.output_band_size; ++i) {
        if (tick < cooldown_until_[i]) continue;

        const std::uint32_t slot = start + i;
        const NeuronHandle h = arena.handleAt(slot);
        if (h.isNull()) continue;
        const Neuron* n = arena.resolve(h);
        if (!n) continue;
        if (n->activation < cfg.output_fire_threshold) continue;

        // Map slot offset -> character. Anything outside printable ASCII is
        // rendered as '?' to keep the text panel readable.
        int code = static_cast<int>(cfg.output_char_offset) +
                   static_cast<int>(i);
        char c = (code >= 32 && code <= 126) ? static_cast<char>(code) : '?';

        current_ += c;
        history_.push_back(static_cast<std::byte>(static_cast<unsigned char>(c)));

        if (cfg.output_line_width > 0 &&
            current_.size() >= cfg.output_line_width) {
            lines_.push_back(std::move(current_));
            current_.clear();
            const std::size_t cap =
                cfg.output_max_lines > 0 ? cfg.output_max_lines : 8u;
            while (lines_.size() > cap) {
                lines_.pop_front();
            }
        }

        cooldown_until_[i] = tick + cfg.output_cooldown_ticks;
    }
}

}  // namespace nk
