#pragma once

namespace nk {
class Simulator;
}

namespace nk::viz {

// Run the GLFW window event loop. Returns when the window is closed.
// Returns the process exit code (0 on success).
int runApp(Simulator& sim);

}  // namespace nk::viz
