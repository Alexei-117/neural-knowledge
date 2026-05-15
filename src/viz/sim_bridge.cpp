#include "sim_bridge.hpp"

#include "simulator.hpp"

namespace nk::viz {

std::shared_ptr<const Snapshot> SimBridge::latest() const noexcept {
    return sim_->snapshot();
}

void SimBridge::send(Command cmd) {
    sim_->send(std::move(cmd));
}

}  // namespace nk::viz
