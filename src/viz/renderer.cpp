#include "renderer.hpp"

#include "camera.hpp"
#include "shader.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace nk::viz {

namespace {

// Neuron color is keyed by connection_count / max_connections.
// Dark base -> warm orange midtone -> bright yellow.
constexpr const char* kNeuronVS = R"(#version 330 core
layout(location = 0) in vec2 a_quad;
layout(location = 1) in vec2 a_center;
layout(location = 2) in float a_intensity;  // [0, 1] connection fraction
uniform mat4 u_mvp;
uniform float u_radius;
out vec2 v_uv;
out float v_t;
void main() {
    v_uv = a_quad;
    v_t  = a_intensity;
    vec2 world = a_center + a_quad * u_radius;
    gl_Position = u_mvp * vec4(world, 0.0, 1.0);
}
)";

constexpr const char* kNeuronFS = R"(#version 330 core
in vec2 v_uv;
in float v_t;
out vec4 frag;
void main() {
    float r2 = dot(v_uv, v_uv);
    if (r2 > 1.0) discard;
    float t = clamp(v_t, 0.0, 1.0);
    // Dark base anchor: clearly distinct from the (0.05, 0.05, 0.08)
    // background so neurons with total-degree 0 still read as dots.
    vec3 dark   = vec3(0.30, 0.30, 0.36);
    vec3 mid    = vec3(0.85, 0.45, 0.05);
    vec3 bright = vec3(1.00, 0.95, 0.15);
    vec3 c = (t < 0.5)
        ? mix(dark, mid, t * 2.0)
        : mix(mid, bright, (t - 0.5) * 2.0);
    // 1.0 in the center, fading to 0 at the disk edge.
    float edge_soft = 1.0 - smoothstep(0.7, 1.0, r2);
    frag = vec4(c, edge_soft);
}
)";

constexpr const char* kEdgeVS = R"(#version 330 core
layout(location = 0) in vec2 a_pos;
layout(location = 1) in float a_strength;
uniform mat4 u_mvp;
out float v_strength;
void main() {
    v_strength = a_strength;
    gl_Position = u_mvp * vec4(a_pos, 0.0, 1.0);
}
)";

constexpr const char* kEdgeFS = R"(#version 330 core
in float v_strength;
uniform float u_alpha_scale;
out vec4 frag;
void main() {
    vec3 cold = vec3(0.20, 0.50, 0.90);
    vec3 hot  = vec3(1.00, 0.75, 0.20);
    float t = clamp(v_strength, 0.0, 1.0);
    vec3 c = mix(cold, hot, t);
    float a = (0.20 + 0.80 * t) * u_alpha_scale;
    frag = vec4(c, clamp(a, 0.0, 1.0));
}
)";

struct EdgeVertex {
    float x, y;
    float strength;
};

struct InstanceData {
    float cx, cy;
    float intensity;
};

}  // namespace

Renderer::Renderer() = default;
Renderer::~Renderer() { destroy(); }

void Renderer::destroy() {
    if (neuron_prog_)      glDeleteProgram(neuron_prog_);
    if (edge_prog_)        glDeleteProgram(edge_prog_);
    if (neuron_vao_)       glDeleteVertexArrays(1, &neuron_vao_);
    if (edge_vao_)         glDeleteVertexArrays(1, &edge_vao_);
    if (neuron_quad_vbo_)  glDeleteBuffers(1, &neuron_quad_vbo_);
    if (neuron_inst_vbo_)  glDeleteBuffers(1, &neuron_inst_vbo_);
    if (edge_vbo_)         glDeleteBuffers(1, &edge_vbo_);
    neuron_prog_ = edge_prog_ = 0;
    neuron_vao_ = edge_vao_ = 0;
    neuron_quad_vbo_ = neuron_inst_vbo_ = edge_vbo_ = 0;
    ready_ = false;
}

bool Renderer::init(int max_neurons, int max_edges) {
    max_neurons_ = max_neurons;
    max_edges_   = max_edges;

    neuron_prog_ = linkProgram(kNeuronVS, kNeuronFS);
    edge_prog_   = linkProgram(kEdgeVS,   kEdgeFS);
    if (!neuron_prog_ || !edge_prog_) {
        std::fprintf(stderr, "Renderer: shader build failed\n");
        return false;
    }

    neuron_u_mvp_    = glGetUniformLocation(neuron_prog_, "u_mvp");
    neuron_u_radius_ = glGetUniformLocation(neuron_prog_, "u_radius");
    edge_u_mvp_      = glGetUniformLocation(edge_prog_, "u_mvp");
    edge_u_alpha_    = glGetUniformLocation(edge_prog_, "u_alpha_scale");

    // Neuron unit quad (6 verts).
    static const float kQuad[12] = {
        -1.0f, -1.0f,   1.0f, -1.0f,   1.0f,  1.0f,
        -1.0f, -1.0f,   1.0f,  1.0f,  -1.0f,  1.0f,
    };
    glGenVertexArrays(1, &neuron_vao_);
    glGenBuffers(1, &neuron_quad_vbo_);
    glGenBuffers(1, &neuron_inst_vbo_);
    glBindVertexArray(neuron_vao_);

    glBindBuffer(GL_ARRAY_BUFFER, neuron_quad_vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);
    glVertexAttribDivisor(0, 0);

    glBindBuffer(GL_ARRAY_BUFFER, neuron_inst_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(sizeof(InstanceData) * static_cast<std::size_t>(max_neurons_)),
                 nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(InstanceData),
        reinterpret_cast<void*>(offsetof(InstanceData, cx)));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(InstanceData),
        reinterpret_cast<void*>(offsetof(InstanceData, intensity)));
    glVertexAttribDivisor(2, 1);

    // Edge buffer: 6 vertices per edge (two triangles forming a thick quad).
    glGenVertexArrays(1, &edge_vao_);
    glGenBuffers(1, &edge_vbo_);
    glBindVertexArray(edge_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, edge_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(sizeof(EdgeVertex) * 6 * static_cast<std::size_t>(max_edges_)),
                 nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(EdgeVertex),
        reinterpret_cast<void*>(offsetof(EdgeVertex, x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(EdgeVertex),
        reinterpret_cast<void*>(offsetof(EdgeVertex, strength)));

    glBindVertexArray(0);

    ready_ = true;
    return true;
}

void Renderer::render(const Snapshot&   snap,
                      const Camera&     cam,
                      const RenderOpts& opts) {
    if (!ready_) return;

    const auto mvp = cam.matrix();

    // ImGui's OpenGL backend leaves GL_SCISSOR_TEST behind on some drivers
    // even though it tries to restore state. Force a known-good baseline.
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBlendEquation(GL_FUNC_ADD);

    // ----- Edges as extruded triangle quads -----------------------------
    if (opts.draw_edges && !snap.edges.empty()) {
        std::vector<EdgeVertex> verts;
        const std::size_t to_draw =
            std::min<std::size_t>(snap.edges.size(),
                                  static_cast<std::size_t>(max_edges_));
        verts.reserve(to_draw * 6);

        const float t_min = opts.edge_thickness_min;
        const float t_max = opts.edge_thickness_max;

        for (std::size_t i = 0; i < to_draw; ++i) {
            const auto& e = snap.edges[i];
            const float ax = static_cast<float>(e.from_slot % snap.grid_width);
            const float ay = static_cast<float>(e.from_slot / snap.grid_width);
            const float bx = static_cast<float>(e.to_slot   % snap.grid_width);
            const float by = static_cast<float>(e.to_slot   / snap.grid_width);

            float dx = bx - ax;
            float dy = by - ay;
            const float len2 = dx * dx + dy * dy;
            if (len2 < 1e-12f) continue;
            const float inv_len = 1.0f / std::sqrt(len2);
            dx *= inv_len;
            dy *= inv_len;
            // Perpendicular unit vector.
            const float px = -dy;
            const float py =  dx;

            const float s = std::clamp(e.strength, 0.0f, 1.0f);
            const float half = 0.5f * (t_min + s * (t_max - t_min));
            const float ox = px * half;
            const float oy = py * half;

            const EdgeVertex a_lo{ax - ox, ay - oy, e.strength};
            const EdgeVertex a_hi{ax + ox, ay + oy, e.strength};
            const EdgeVertex b_lo{bx - ox, by - oy, e.strength};
            const EdgeVertex b_hi{bx + ox, by + oy, e.strength};

            // Two triangles per edge.
            verts.push_back(a_lo); verts.push_back(a_hi); verts.push_back(b_lo);
            verts.push_back(a_hi); verts.push_back(b_hi); verts.push_back(b_lo);
        }

        glBindVertexArray(edge_vao_);
        glBindBuffer(GL_ARRAY_BUFFER, edge_vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(sizeof(EdgeVertex) * verts.size()),
                        verts.data());
        glUseProgram(edge_prog_);
        glUniformMatrix4fv(edge_u_mvp_, 1, GL_FALSE, mvp.data());
        glUniform1f(edge_u_alpha_, opts.edge_alpha_scale);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
    }

    // ----- Neurons (instanced quads, color keyed on connection count) ---
    if (opts.draw_neurons && !snap.neurons.empty()) {
        std::vector<InstanceData> insts;
        const std::size_t to_draw =
            std::min<std::size_t>(snap.neurons.size(),
                                  static_cast<std::size_t>(max_neurons_));
        insts.reserve(to_draw);

        const float denom = static_cast<float>(std::max<std::uint16_t>(1, snap.max_connections));

        for (std::size_t i = 0; i < to_draw; ++i) {
            const auto& n = snap.neurons[i];
            const float x = static_cast<float>(n.slot % snap.grid_width);
            const float y = static_cast<float>(n.slot / snap.grid_width);
            // Total degree (in + out) under the strict-clamp invariant.
            const float total = static_cast<float>(n.connection_count) +
                                static_cast<float>(n.indegree);
            const float intensity = std::clamp(total / denom, 0.0f, 1.0f);
            insts.push_back({x, y, intensity});
        }
        glBindVertexArray(neuron_vao_);
        glBindBuffer(GL_ARRAY_BUFFER, neuron_inst_vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(sizeof(InstanceData) * insts.size()),
                        insts.data());
        glUseProgram(neuron_prog_);
        glUniformMatrix4fv(neuron_u_mvp_, 1, GL_FALSE, mvp.data());
        glUniform1f(neuron_u_radius_, opts.neuron_radius);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(insts.size()));
    }

    glBindVertexArray(0);
    glUseProgram(0);

    // Cheap periodic diagnostic. Helps confirm what the renderer is
    // actually being asked to draw vs what the user is seeing on screen.
    static int frame_counter = 0;
    if (++frame_counter >= 120) {  // ~2 seconds at 60 fps
        frame_counter = 0;
        const std::size_t want_neurons = snap.neurons.size();
        const std::size_t want_edges   = snap.edges.size();
        const std::size_t drew_neurons =
            std::min<std::size_t>(want_neurons,
                                  static_cast<std::size_t>(max_neurons_));
        const std::size_t drew_edges =
            std::min<std::size_t>(want_edges,
                                  static_cast<std::size_t>(max_edges_));
        GLenum err = glGetError();
        std::fprintf(stdout,
            "[renderer] snap.live=%u snap.neurons=%zu snap.edges=%zu  "
            "buf_max_neurons=%d buf_max_edges=%d  "
            "drew_neurons=%zu drew_edges=%zu  glGetError=0x%04x\n",
            snap.stats.live_neurons,
            want_neurons, want_edges,
            max_neurons_, max_edges_,
            drew_neurons, drew_edges,
            static_cast<unsigned>(err));
        std::fflush(stdout);
    }
}

}  // namespace nk::viz
