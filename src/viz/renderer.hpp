#pragma once

#include <glad/glad.h>

#include <neural_knowledge/snapshot.hpp>

namespace nk::viz {

class Camera;

struct RenderOpts {
    float neuron_radius      = 0.22f;  // world units; cells are 1.0 wide
    float edge_thickness_min = 0.04f;  // world units, applied at strength=0
    float edge_thickness_max = 0.22f;  // world units, applied at strength=1
    float edge_alpha_scale   = 1.0f;
    bool  draw_edges         = true;
    bool  draw_neurons       = true;
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&)            = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(int max_neurons, int max_edges);

    void render(const Snapshot&   snap,
                const Camera&     cam,
                const RenderOpts& opts);

private:
    void destroy();

    GLuint neuron_prog_      = 0;
    GLuint neuron_vao_       = 0;
    GLuint neuron_quad_vbo_  = 0;
    GLuint neuron_inst_vbo_  = 0;
    GLint  neuron_u_mvp_     = -1;
    GLint  neuron_u_radius_  = -1;

    GLuint edge_prog_        = 0;
    GLuint edge_vao_         = 0;
    GLuint edge_vbo_         = 0;
    GLint  edge_u_mvp_       = -1;
    GLint  edge_u_alpha_     = -1;

    int max_neurons_ = 0;
    int max_edges_   = 0;
    bool ready_      = false;
};

}  // namespace nk::viz
