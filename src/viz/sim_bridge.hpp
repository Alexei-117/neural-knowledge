#pragma once

#include <neural_knowledge/command.hpp>
#include <neural_knowledge/snapshot.hpp>

#include <memory>

namespace nk {
class Simulator;
}

namespace nk::viz {

// Thin facade so the UI doesn't directly include simulator.hpp.
class SimBridge {
public:
    explicit SimBridge(Simulator& sim) noexcept : sim_(&sim) {}

    std::shared_ptr<const Snapshot> latest() const noexcept;
    void send(Command cmd);

    Simulator& sim() noexcept { return *sim_; }

private:
    Simulator* sim_;
};

}  // namespace nk::viz
