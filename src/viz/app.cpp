#include "app.hpp"

#include "camera.hpp"
#include "panels.hpp"
#include "renderer.hpp"
#include "sim_bridge.hpp"

#include "byte_loader.hpp"
#include "file_dialog.hpp"
#include "simulator.hpp"

#include <neural_knowledge/sim_config.hpp>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <cstdio>

namespace nk::viz {

namespace {

struct AppState {
    Camera         camera;
    Renderer       renderer;
    PanelState     panel;
    SimBridge*     bridge = nullptr;
    bool           panning = false;
    double         last_x = 0.0;
    double         last_y = 0.0;
};

void glfwErrorCallback(int code, const char* msg) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, msg ? msg : "");
}

void framebufferSizeCallback(GLFWwindow* w, int width, int height) {
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(w));
    if (!st) return;
    glViewport(0, 0, width, height);
    st->camera.setViewport(width, height);
}

void mouseButtonCallback(GLFWwindow* w, int button, int action, int /*mods*/) {
    auto& io = ImGui::GetIO();
    if (io.WantCaptureMouse) return;
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(w));
    if (!st) return;
    if (button == GLFW_MOUSE_BUTTON_MIDDLE || button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS) {
            st->panning = true;
            glfwGetCursorPos(w, &st->last_x, &st->last_y);
        } else if (action == GLFW_RELEASE) {
            st->panning = false;
        }
    }
}

void cursorPosCallback(GLFWwindow* w, double x, double y) {
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(w));
    if (!st) return;
    if (!st->panning) return;
    auto& io = ImGui::GetIO();
    if (io.WantCaptureMouse) return;
    const double dx = x - st->last_x;
    const double dy = y - st->last_y;
    st->last_x = x;
    st->last_y = y;
    st->camera.panPixels(dx, dy);
}

void scrollCallback(GLFWwindow* w, double /*xoff*/, double yoff) {
    auto& io = ImGui::GetIO();
    if (io.WantCaptureMouse) return;
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(w));
    if (!st) return;
    double cx = 0, cy = 0;
    glfwGetCursorPos(w, &cx, &cy);
    const float factor = (yoff > 0) ? 1.10f : (1.0f / 1.10f);
    st->camera.zoomAtPixel(cx, cy, factor);
}

void keyCallback(GLFWwindow* w, int key, int /*sc*/, int action, int /*mods*/) {
    auto& io = ImGui::GetIO();
    if (io.WantCaptureKeyboard) return;
    if (action != GLFW_PRESS) return;
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(w));
    if (!st) return;

    if (key == GLFW_KEY_SPACE) {
        st->camera.resetToFit(static_cast<int>(st->bridge->sim().config().grid_width),
                              static_cast<int>(st->bridge->sim().config().grid_height));
    } else if (key == GLFW_KEY_P) {
        st->panel.paused = !st->panel.paused;
        st->bridge->send(st->panel.paused ? Command{CmdPause{}} : Command{CmdResume{}});
    } else if (key == GLFW_KEY_PERIOD) {
        st->bridge->send(CmdStep{});
    } else if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(w, GLFW_TRUE);
    }
}

}  // namespace

int runApp(Simulator& sim) {
    glfwSetErrorCallback(&glfwErrorCallback);
    if (!glfwInit()) {
        std::fprintf(stderr, "glfwInit failed\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,        GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(1280, 800, "neural-knowledge", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "glfwCreateWindow failed\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::fprintf(stderr, "glad load failed\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // ImGui core (no backends yet).
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    AppState st;
    SimBridge bridge(sim);
    st.bridge = &bridge;

    int fb_w = 0, fb_h = 0;
    glfwGetFramebufferSize(window, &fb_w, &fb_h);
    glViewport(0, 0, fb_w, fb_h);
    st.camera.setViewport(fb_w, fb_h);
    st.camera.resetToFit(static_cast<int>(sim.config().grid_width),
                         static_cast<int>(sim.config().grid_height));

    // Size renderer buffers around the *live* population, not the whole
    // arena (a 1000x1000 grid would otherwise demand >1 GB of GPU memory).
    // 4x headroom on target_active_neurons, with a sane floor and ceiling.
    constexpr int kRendererMaxNeurons = 1000000;
    constexpr int kRendererMaxEdges   = 4000000;
    // Headroom over the *static* worst case: the arena can hold one neuron
    // per slot, so size buffers to grid_width * grid_height. Anything less
    // can truncate dots once target_active_neurons gets large.
    const std::uint64_t arena_cap =
        static_cast<std::uint64_t>(sim.config().grid_width) *
        static_cast<std::uint64_t>(sim.config().grid_height);
    int max_neurons = static_cast<int>(
        std::min<std::uint64_t>(arena_cap,
                                static_cast<std::uint64_t>(kRendererMaxNeurons)));
    if (max_neurons < 1024) max_neurons = 1024;
    const std::uint64_t edges_want =
        static_cast<std::uint64_t>(max_neurons) *
        static_cast<std::uint64_t>(sim.config().max_connections);
    int max_edges = static_cast<int>(
        std::min<std::uint64_t>(edges_want,
                                static_cast<std::uint64_t>(kRendererMaxEdges)));
    std::fprintf(stdout,
        "Renderer init: arena_cap=%llu target=%u max_conn=%u  "
        "buf_max_neurons=%d buf_max_edges=%d\n",
        static_cast<unsigned long long>(arena_cap),
        sim.config().target_active_neurons,
        static_cast<unsigned>(sim.config().max_connections),
        max_neurons, max_edges);
    std::fflush(stdout);
    if (!st.renderer.init(max_neurons, max_edges)) {
        std::fprintf(stderr, "Renderer init failed\n");
    }

    // Install our callbacks FIRST. ImGui's backend init below will save these
    // as the "previous user callbacks" and chain to them, so ImGui still
    // receives all input events.
    glfwSetWindowUserPointer(window, &st);
    glfwSetFramebufferSizeCallback(window, &framebufferSizeCallback);
    glfwSetMouseButtonCallback     (window, &mouseButtonCallback);
    glfwSetCursorPosCallback       (window, &cursorPosCallback);
    glfwSetScrollCallback          (window, &scrollCallback);
    glfwSetKeyCallback             (window, &keyCallback);

    // ImGui backends — chains onto the callbacks above.
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        auto snap = bridge.latest();
        if (!snap) snap = std::make_shared<Snapshot>();

        const bool wants_file = drawControlPanel(bridge, *snap, st.panel);
        if (wants_file) {
            if (auto p = nk::io::openFileDialog("Choose input bytes")) {
                if (auto bytes = nk::io::loadBytes(*p)) {
                    bridge.send(CmdLoadInput{std::move(*bytes)});
                }
            }
        }

        glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        st.renderer.render(*snap, st.camera, st.panel.render_opts);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

}  // namespace nk::viz
