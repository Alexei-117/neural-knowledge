#include "simulator.hpp"

#include "arena.hpp"
#include "input_bus.hpp"
#include "plasticity.hpp"
#include "propagation.hpp"
#include "rng.hpp"
#include "snapshot_builder.hpp"

#include <algorithm>
#include <chrono>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>

namespace nk {

Simulator::Simulator(SimConfig cfg)
    : cfg_(cfg),
      arena_(std::make_unique<Arena>(cfg)),
      input_(std::make_unique<InputBus>(cfg)),
      rng_(std::make_unique<Rng>(cfg.seed)) {
    seedInitialPopulation();
    // Publish an empty initial snapshot so any UI that loads early sees
    // a well-formed shape.
    auto snap = std::make_shared<Snapshot>();
    buildSnapshot(*arena_, cfg_, 0, *snap);
    std::lock_guard<std::mutex> lk(published_mtx_);
    published_ = snap;
}

Simulator::~Simulator() {
    stop();
}

void Simulator::seedInitialPopulation() {
    // Allocate sensory band first at fixed slot indices.
    const std::uint32_t band = std::min(cfg_.sensory_band_size,
                                        cfg_.arena_capacity());
    for (std::uint32_t i = 0; i < band; ++i) {
        const NeuronHandle h = arena_->allocateAt(i);
        if (Neuron* n = arena_->resolve(h)) {
            n->sensory = true;
        }
    }
    // Then scatter the remaining target population randomly.
    const std::uint32_t already = arena_->liveCount();
    const std::uint32_t want = (cfg_.target_active_neurons > already)
        ? (cfg_.target_active_neurons - already)
        : 0u;
    for (std::uint32_t i = 0; i < want; ++i) {
        if (arena_->allocateAnywhere(*rng_).isNull()) break;
    }
}

void Simulator::feed(std::span<const std::byte> bytes) {
    std::vector<std::byte> copy(bytes.begin(), bytes.end());
    send(CmdLoadInput{std::move(copy)});
}

void Simulator::send(Command cmd) {
    std::lock_guard<std::mutex> lk(cmd_mtx_);
    cmd_queue_.push_back(std::move(cmd));
}

std::shared_ptr<const Snapshot> Simulator::snapshot() const noexcept {
    std::lock_guard<std::mutex> lk(published_mtx_);
    return published_;
}

void Simulator::drainCommands() {
    std::vector<Command> local;
    {
        std::lock_guard<std::mutex> lk(cmd_mtx_);
        local.swap(cmd_queue_);
    }
    for (Command& cmd : local) {
        std::visit([&](auto&& c) {
            using T = std::decay_t<decltype(c)>;
            if constexpr (std::is_same_v<T, CmdPause>) {
                paused_.store(true, std::memory_order_release);
            } else if constexpr (std::is_same_v<T, CmdResume>) {
                paused_.store(false, std::memory_order_release);
            } else if constexpr (std::is_same_v<T, CmdStep>) {
                single_step_.store(true, std::memory_order_release);
            } else if constexpr (std::is_same_v<T, CmdSetTickRate>) {
                tick_rate_hz_.store(std::max(1.0f, c.hz), std::memory_order_release);
            } else if constexpr (std::is_same_v<T, CmdLoadInput>) {
                input_->feed(std::span<const std::byte>(c.bytes));
            } else if constexpr (std::is_same_v<T, CmdReset>) {
                arena_ = std::make_unique<Arena>(cfg_);
                input_ = std::make_unique<InputBus>(cfg_);
                rng_   = std::make_unique<Rng>(cfg_.seed);
                seedInitialPopulation();
                tick_.store(0, std::memory_order_release);
            }
        }, cmd);
    }
}

void Simulator::step() {
    // Drain any pending commands. Safe whether or not the worker is running
    // because cmd_mtx_ is held inside drainCommands().
    drainCommands();

    const std::uint64_t t = tick_.load(std::memory_order_acquire);

    // Phase 1: input injection.
    input_->inject(*arena_, cfg_);

    // Phases 2-4: compute (no structural mutation).
    propagate(*arena_, cfg_);
    hebbianUpdate(*arena_, cfg_);
    globalDecay(*arena_, cfg_);

    // Phase 5-10: structural mutation. Use forked RNGs for determinism.
    {
        Rng r = rng_->split(/*phase=*/1, t);
        pruneConnections(*arena_, cfg_);
        attemptConnect(*arena_, cfg_, r);
    }
    {
        Rng r = rng_->split(/*phase=*/2, t);
        updateIsolation(*arena_, cfg_, r, t);
    }
    {
        Rng r = rng_->split(/*phase=*/3, t);
        movementStep(*arena_, cfg_, r);
    }
    deathPass(*arena_, cfg_);
    {
        Rng r = rng_->split(/*phase=*/4, t);
        birthPass(*arena_, cfg_, r);
    }

    // Phase 11: snapshot.
    auto snap = std::make_shared<Snapshot>();
    buildSnapshot(*arena_, cfg_, t + 1, *snap);
    {
        std::lock_guard<std::mutex> lk(published_mtx_);
        published_ = snap;
    }

    // Phase 12: swap activations.
    swapActivations(*arena_);

    tick_.store(t + 1, std::memory_order_release);
}

void Simulator::start() {
    if (running_.exchange(true, std::memory_order_acq_rel)) return;
    worker_ = std::thread(&Simulator::workerMain, this);
}

void Simulator::stop() noexcept {
    if (!running_.exchange(false, std::memory_order_acq_rel)) return;
    if (worker_.joinable()) worker_.join();
}

void Simulator::workerMain() {
    using clock = std::chrono::steady_clock;
    auto last = clock::now();

    while (running_.load(std::memory_order_acquire)) {
        drainCommands();

        const bool paused = paused_.load(std::memory_order_acquire);
        const bool single = single_step_.exchange(false, std::memory_order_acq_rel);

        if (!paused || single) {
            step();
        }

        // Pace to target tick rate.
        const float hz = std::max(1.0f, tick_rate_hz_.load(std::memory_order_acquire));
        const auto target_period = std::chrono::nanoseconds(
            static_cast<long long>(1.0e9f / hz));
        const auto next = last + target_period;
        last = next;
        const auto now = clock::now();
        if (next > now) {
            std::this_thread::sleep_for(next - now);
        } else {
            // Falling behind; reset baseline to avoid spiral.
            last = clock::now();
            // Yield to keep the OS scheduler honest.
            std::this_thread::yield();
        }
    }
}

}  // namespace nk
