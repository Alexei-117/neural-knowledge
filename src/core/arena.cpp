#include "arena.hpp"

#include "rng.hpp"

#include <algorithm>
#include <cassert>

namespace nk {

Arena::Arena(const SimConfig& cfg)
    : cfg_(cfg), slots_(cfg.arena_capacity()) {
    free_list_.reserve(cfg.arena_capacity());
    // Push slots onto the free list in reverse so allocateAnywhere returns
    // ascending indices first (good for cache locality during warmup).
    for (std::uint32_t i = cfg.arena_capacity(); i-- > 0;) {
        free_list_.push_back(i);
    }
}

std::uint32_t Arena::slotAt(int r, int c) const noexcept {
    return static_cast<std::uint32_t>(r) * cfg_.grid_width + static_cast<std::uint32_t>(c);
}

NeuronHandle Arena::handleAt(std::uint32_t slot) const noexcept {
    if (slot >= capacity() || !slots_[slot].alive) return {};
    return NeuronHandle{slot, slots_[slot].generation};
}

NeuronHandle Arena::allocateInternal(std::uint32_t slot) {
    Slot& s = slots_[slot];
    s.neuron = Neuron{};                        // zero-init
    s.generation = s.generation + 1u;           // never 0 (first alloc -> 1)
    if (s.generation == 0) s.generation = 1;    // wrap defense
    s.alive = true;
    ++live_count_;
    return NeuronHandle{slot, s.generation};
}

NeuronHandle Arena::allocateAt(std::uint32_t slot) {
    if (slot >= capacity()) return {};
    if (slots_[slot].alive) return {};
    // Remove `slot` from the free list (linear scan; sensory allocation is
    // a one-time startup event, so cost doesn't matter).
    auto it = std::find(free_list_.begin(), free_list_.end(), slot);
    if (it != free_list_.end()) {
        free_list_.erase(it);
    }
    return allocateInternal(slot);
}

NeuronHandle Arena::allocateAnywhere(Rng& rng) {
    if (free_list_.empty()) return {};
    // Pick a random free slot to avoid clumping.
    const std::uint32_t i = rng.below(static_cast<std::uint32_t>(free_list_.size()));
    const std::uint32_t slot = free_list_[i];
    free_list_[i] = free_list_.back();
    free_list_.pop_back();
    return allocateInternal(slot);
}

void Arena::removeBackEdgeFrom(Neuron& peer, NeuronHandle dying) {
    for (std::uint16_t k = 0; k < peer.connection_count;) {
        const Connection& c = peer.connections[k];
        if (c.peer == dying) {
            // compact-swap-with-last
            peer.connections[k] = peer.connections[peer.connection_count - 1u];
            peer.connection_count = static_cast<std::uint16_t>(peer.connection_count - 1u);
            // do not advance k; new element at k needs checking too
        } else {
            ++k;
        }
    }
}

void Arena::free(NeuronHandle h) {
    if (!alive(h)) return;
    Slot& s = slots_[h.slot];
    Neuron& n = s.neuron;

    // Notify every live peer of every outgoing edge:
    //   - this neuron was the SOURCE of an edge whose TARGET was the peer, so
    //     the peer loses one incoming → peer.indegree--
    //   - the peer may also have a reciprocal outgoing edge back to us;
    //     `removeBackEdgeFrom` strips it (peer.connection_count--).
    for (std::uint16_t k = 0; k < n.connection_count; ++k) {
        const Connection& c = n.connections[k];
        if (auto* peer = resolve(c.peer)) {
            if (peer->indegree > 0) --peer->indegree;
            removeBackEdgeFrom(*peer, h);
        }
    }

    n.connection_count = 0;
    s.alive = false;
    // Bump generation so any lingering handles fail to resolve.
    s.generation = s.generation + 1u;
    if (s.generation == 0) s.generation = 1;
    free_list_.push_back(h.slot);
    --live_count_;
}

Neuron* Arena::resolve(NeuronHandle h) noexcept {
    if (h.isNull() || h.slot >= capacity()) return nullptr;
    Slot& s = slots_[h.slot];
    if (!s.alive || s.generation != h.generation) return nullptr;
    return &s.neuron;
}

const Neuron* Arena::resolve(NeuronHandle h) const noexcept {
    if (h.isNull() || h.slot >= capacity()) return nullptr;
    const Slot& s = slots_[h.slot];
    if (!s.alive || s.generation != h.generation) return nullptr;
    return &s.neuron;
}

bool Arena::alive(NeuronHandle h) const noexcept {
    return resolve(h) != nullptr;
}

void Arena::neighbors(std::uint32_t              slot,
                      std::uint16_t              radius,
                      std::vector<NeuronHandle>& out) const {
    if (slot >= capacity()) return;
    const int r0 = row(slot);
    const int c0 = col(slot);
    const int rad = static_cast<int>(radius);
    const int W = static_cast<int>(cfg_.grid_width);
    const int H = static_cast<int>(cfg_.grid_height);
    const int r_lo = std::max(0, r0 - rad);
    const int r_hi = std::min(H - 1, r0 + rad);
    const int c_lo = std::max(0, c0 - rad);
    const int c_hi = std::min(W - 1, c0 + rad);
    for (int r = r_lo; r <= r_hi; ++r) {
        for (int c = c_lo; c <= c_hi; ++c) {
            if (r == r0 && c == c0) continue;
            const std::uint32_t idx = static_cast<std::uint32_t>(r) * cfg_.grid_width
                                    + static_cast<std::uint32_t>(c);
            const Slot& s = slots_[idx];
            if (s.alive) out.push_back(NeuronHandle{idx, s.generation});
        }
    }
}

void Arena::emptyNeighbors(std::uint32_t               slot,
                           std::uint16_t               radius,
                           std::vector<std::uint32_t>& out) const {
    if (slot >= capacity()) return;
    const int r0 = row(slot);
    const int c0 = col(slot);
    const int rad = static_cast<int>(radius);
    const int W = static_cast<int>(cfg_.grid_width);
    const int H = static_cast<int>(cfg_.grid_height);
    const int r_lo = std::max(0, r0 - rad);
    const int r_hi = std::min(H - 1, r0 + rad);
    const int c_lo = std::max(0, c0 - rad);
    const int c_hi = std::min(W - 1, c0 + rad);
    for (int r = r_lo; r <= r_hi; ++r) {
        for (int c = c_lo; c <= c_hi; ++c) {
            if (r == r0 && c == c0) continue;
            const std::uint32_t idx = static_cast<std::uint32_t>(r) * cfg_.grid_width
                                    + static_cast<std::uint32_t>(c);
            if (!slots_[idx].alive) out.push_back(idx);
        }
    }
}

NeuronHandle Arena::moveTo(NeuronHandle h, std::uint32_t target) {
    if (target >= capacity()) return {};
    if (!alive(h)) return {};
    if (slots_[target].alive) return {};
    if (target == h.slot) return h;

    Slot& src = slots_[h.slot];
    Slot& dst = slots_[target];

    // 1) Copy neuron data into target slot.
    dst.neuron = src.neuron;
    dst.generation = dst.generation + 1u;
    if (dst.generation == 0) dst.generation = 1;
    dst.alive = true;
    const NeuronHandle new_h{target, dst.generation};

    // Remove `target` from free list (was free).
    {
        auto it = std::find(free_list_.begin(), free_list_.end(), target);
        if (it != free_list_.end()) {
            free_list_.erase(it);
        }
    }

    // 2) Notify peers: rewrite their connections that point to the old handle.
    Neuron& moved = dst.neuron;
    for (std::uint16_t k = 0; k < moved.connection_count; ++k) {
        const Connection& c = moved.connections[k];
        Neuron* peer = resolve(c.peer);
        if (!peer) continue;
        for (std::uint16_t j = 0; j < peer->connection_count; ++j) {
            if (peer->connections[j].peer == h) {
                peer->connections[j].peer = new_h;
                break;  // a peer has at most one edge back to us
            }
        }
    }

    // 3) Bump old slot's generation, mark dead, push onto free list.
    src.alive = false;
    src.neuron.connection_count = 0;
    src.generation = src.generation + 1u;
    if (src.generation == 0) src.generation = 1;
    free_list_.push_back(h.slot);

    // live_count_ unchanged.
    return new_h;
}

std::uint32_t Arena::totalConnections() const noexcept {
    std::uint32_t sum = 0;
    for (const Slot& s : slots_) {
        if (s.alive) sum += s.neuron.connection_count;
    }
    return sum;
}

void Arena::sampleLive(std::uint32_t n, Rng& rng, std::vector<NeuronHandle>& out) const {
    if (live_count_ == 0 || n == 0) return;
    // Reservoir-style: scan once, accept with prob n/remaining.
    // Simpler: enumerate live, then random-shuffle the first n.
    std::vector<NeuronHandle> live;
    live.reserve(live_count_);
    forEachLive([&](NeuronHandle h, const Neuron&) { live.push_back(h); });
    const std::uint32_t take = std::min(n, static_cast<std::uint32_t>(live.size()));
    // Partial Fisher-Yates: pick `take` distinct picks.
    for (std::uint32_t i = 0; i < take; ++i) {
        const std::uint32_t j = i + rng.below(static_cast<std::uint32_t>(live.size()) - i);
        std::swap(live[i], live[j]);
        out.push_back(live[i]);
    }
}

}  // namespace nk
