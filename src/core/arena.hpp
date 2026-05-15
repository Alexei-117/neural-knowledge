#pragma once

#include "handle.hpp"
#include "neuron.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace nk {

class Rng;

struct Slot {
    Neuron        neuron{};
    std::uint32_t generation = 0;  // 0 == never allocated
    bool          alive      = false;
};

class Arena {
public:
    explicit Arena(const SimConfig& cfg);

    // ----- Storage --------------------------------------------------------

    // Allocate at a *specific* slot (must currently be empty). Returns the
    // resulting handle, or a null handle if the slot is occupied / oob.
    NeuronHandle allocateAt(std::uint32_t slot);

    // Allocate at any free slot. Returns null handle if arena is full.
    NeuronHandle allocateAnywhere(Rng& rng);

    // Free a neuron. Iterates its connections and removes the back-edges in
    // each live peer. Bumps generation, pushes slot onto the free list.
    void free(NeuronHandle h);

    // ----- Resolution -----------------------------------------------------

    Neuron*       resolve(NeuronHandle h) noexcept;
    const Neuron* resolve(NeuronHandle h) const noexcept;
    bool          alive(NeuronHandle h) const noexcept;
    NeuronHandle  handleAt(std::uint32_t slot) const noexcept;

    // ----- Spatial queries -----------------------------------------------

    // Push handles of live neurons within Chebyshev `radius` of `slot`
    // (excluding the slot itself) into `out`.
    void neighbors(std::uint32_t                  slot,
                   std::uint16_t                  radius,
                   std::vector<NeuronHandle>&     out) const;

    // Push empty slot indices within Chebyshev `radius` of `slot` into `out`.
    void emptyNeighbors(std::uint32_t              slot,
                        std::uint16_t              radius,
                        std::vector<std::uint32_t>& out) const;

    // Move a neuron from `h.slot` to `target` (which must be empty). Updates
    // peer connections so their stored handles point to the new slot.
    // Returns the new handle, or null on failure.
    NeuronHandle moveTo(NeuronHandle h, std::uint32_t target);

    // ----- Introspection --------------------------------------------------

    std::uint32_t capacity()  const noexcept { return static_cast<std::uint32_t>(slots_.size()); }
    std::uint32_t liveCount() const noexcept { return live_count_; }
    std::uint32_t gridWidth()  const noexcept { return cfg_.grid_width; }
    std::uint32_t gridHeight() const noexcept { return cfg_.grid_height; }
    const SimConfig& config() const noexcept { return cfg_; }

    template <class Fn>
    void forEachLive(Fn&& fn) {
        const std::uint32_t cap = capacity();
        for (std::uint32_t i = 0; i < cap; ++i) {
            if (slots_[i].alive) {
                fn(NeuronHandle{i, slots_[i].generation}, slots_[i].neuron);
            }
        }
    }

    template <class Fn>
    void forEachLive(Fn&& fn) const {
        const std::uint32_t cap = capacity();
        for (std::uint32_t i = 0; i < cap; ++i) {
            if (slots_[i].alive) {
                fn(NeuronHandle{i, slots_[i].generation}, slots_[i].neuron);
            }
        }
    }

    // Total connection count across all live neurons.
    std::uint32_t totalConnections() const noexcept;

    // Sample up to `n` live handles into `out`. Caller clears `out`.
    void sampleLive(std::uint32_t n, Rng& rng, std::vector<NeuronHandle>& out) const;

    // ----- Convenience: slot <-> (row, col) ------------------------------
    constexpr int row(std::uint32_t slot) const noexcept { return static_cast<int>(slot / cfg_.grid_width); }
    constexpr int col(std::uint32_t slot) const noexcept { return static_cast<int>(slot % cfg_.grid_width); }
    std::uint32_t slotAt(int r, int c) const noexcept;

private:
    SimConfig                   cfg_;
    std::vector<Slot>           slots_;
    std::vector<std::uint32_t>  free_list_;
    std::uint32_t               live_count_ = 0;

    NeuronHandle allocateInternal(std::uint32_t slot);
    void         removeBackEdgeFrom(Neuron& peer, NeuronHandle dying);
};

}  // namespace nk
