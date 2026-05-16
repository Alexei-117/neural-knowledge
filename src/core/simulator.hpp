#pragma once

#include <neural_knowledge/command.hpp>
#include <neural_knowledge/sim_config.hpp>
#include <neural_knowledge/snapshot.hpp>

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

namespace nk {

class Arena;
class InputBus;
class OutputBus;
class Rng;

class Simulator {
public:
    explicit Simulator(SimConfig cfg);
    ~Simulator();

    Simulator(const Simulator&)            = delete;
    Simulator& operator=(const Simulator&) = delete;

    // ----- Threaded mode -------------------------------------------------
    void start();             // spawns worker thread
    void stop() noexcept;     // joins
    bool running() const noexcept { return running_.load(std::memory_order_acquire); }

    // ----- Input ---------------------------------------------------------
    // Thread-safe. Enqueues bytes to be fed into the simulator's input ring
    // at the next tick boundary.
    void feed(std::span<const std::byte> bytes);

    // Thread-safe. Enqueues a command (pause/resume/step/load/reset/rate).
    void send(Command cmd);

    // ----- Snapshot (lock-free) ------------------------------------------
    std::shared_ptr<const Snapshot> snapshot() const noexcept;

    // ----- Headless / deterministic mode ---------------------------------
    // Single-step. Must NOT be called while start()-ed.
    void step();
    std::uint64_t tick() const noexcept { return tick_.load(std::memory_order_acquire); }

    // ----- Introspection -------------------------------------------------
    const SimConfig& config() const noexcept { return cfg_; }
    const Arena&     arena()  const noexcept { return *arena_; }

private:
    void workerMain();
    void drainCommands();
    void seedInitialPopulation();

    SimConfig                                cfg_;
    std::unique_ptr<Arena>                   arena_;
    std::unique_ptr<InputBus>                input_;
    std::unique_ptr<OutputBus>               output_;
    std::unique_ptr<Rng>                     rng_;

    mutable std::shared_ptr<const Snapshot>  published_;
    mutable std::mutex                       published_mtx_;

    std::mutex                               cmd_mtx_;
    std::vector<Command>                     cmd_queue_;

    std::atomic<bool>                        running_{false};
    std::atomic<bool>                        paused_{false};
    std::atomic<bool>                        single_step_{false};
    std::atomic<float>                       tick_rate_hz_{1000.0f};
    std::atomic<std::uint64_t>               tick_{0};

    std::thread                              worker_;
};

}  // namespace nk
