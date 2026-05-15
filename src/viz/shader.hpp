#pragma once

#include <glad/glad.h>

#include <string>

namespace nk::viz {

// Compile + link a vertex/fragment program. Returns 0 on failure (and logs).
GLuint linkProgram(const char* vertex_src, const char* fragment_src);

}  // namespace nk::viz
