#include "propagation.hpp"

#include "arena.hpp"

#include <algorithm>

namespace nk {

void propagate(Arena& arena, const SimConfig& cfg) {
    // Each live neuron i:
    //   for each connection c to peer j:
    //     if peer alive: peer.next_activation += gain * i.activation * c.strength
    //     else:          mark connection for prune (strength = 0)
    //   i.next_activation += i.activation * activation_decay  (passive leak)
    arena.forEachLive([&](NeuronHandle /*h*/, Neuron& n) {
        for (std::uint16_t k = 0; k < n.connection_count; ++k) {
            Connection& c = n.connections[k];
            Neuron* peer = arena.resolve(c.peer);
            if (!peer) {
                c.strength = 0.0f;
                continue;
            }
            peer->next_activation += cfg.propagation_gain * n.activation * c.strength;
        }
        n.next_activation += n.activation * cfg.activation_decay;
    });

    // Clamp next_activation to [0, 1] saturating.
    arena.forEachLive([&](NeuronHandle, Neuron& n) {
        n.next_activation = std::clamp(n.next_activation, 0.0f, 1.0f);
    });
}

void hebbianUpdate(Arena& arena, const SimConfig& cfg) {
    arena.forEachLive([&](NeuronHandle /*h*/, Neuron& n) {
        const bool firing_i = n.activation > cfg.fire_threshold;
        for (std::uint16_t k = 0; k < n.connection_count; ++k) {
            Connection& c = n.connections[k];
            const Neuron* peer = arena.resolve(c.peer);
            if (!peer) continue;
            const float a_j = peer->activation;
            const bool firing_j = a_j > cfg.fire_threshold;
            if (firing_i && firing_j) {
                c.strength = std::min(1.0f,
                    c.strength + cfg.hebbian_eta * n.activation * a_j);
            } else {
                c.strength = std::max(0.0f, c.strength - cfg.hebbian_decay);
            }
            ++c.age_ticks;
        }
    });
}

void globalDecay(Arena& arena, const SimConfig& cfg) {
    // Activation leak is folded into propagate() via activation_decay.
    // This hook is reserved for future explicit decays (e.g. homeostasis).
    (void)arena;
    (void)cfg;
}

void swapActivations(Arena& arena) {
    arena.forEachLive([&](NeuronHandle, Neuron& n) {
        n.activation = n.next_activation;
        n.next_activation = 0.0f;
    });
}

}  // namespace nk
