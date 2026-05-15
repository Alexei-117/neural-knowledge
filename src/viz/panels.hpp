#pragma once

#include "renderer.hpp"
#include "stats_ring.hpp"

#include <neural_knowledge/snapshot.hpp>

namespace nk::viz {

class SimBridge;

struct PanelState {
    bool        paused           = false;
    float       tick_rate_hz     = 1000.0f;
    RenderOpts  render_opts{};

    StatsRing<600> edge_history;
    StatsRing<600> strength_history;
    StatsRing<600> cc_history;
};

// Draw the control panel(s). Returns true if the user requested an input file
// to be loaded (the caller handles the file dialog + Simulator::feed).
bool drawControlPanel(SimBridge&        bridge,
                      const Snapshot&   snap,
                      PanelState&       state);

}  // namespace nk::viz
