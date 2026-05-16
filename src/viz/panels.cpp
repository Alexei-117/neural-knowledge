#include "panels.hpp"

#include "sim_bridge.hpp"

#include <imgui.h>

#include <cfloat>
#include <cstddef>

namespace nk::viz {

bool drawControlPanel(SimBridge&      bridge,
                      const Snapshot& snap,
                      PanelState&     state) {
    bool wants_file = false;

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos (ImVec2(vp->WorkPos.x + vp->WorkSize.x - 290, vp->WorkPos.y + 10),
                             ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(280, vp->WorkSize.y - 20), ImGuiCond_FirstUseEver);

    ImGui::Begin("neural-knowledge", nullptr, ImGuiWindowFlags_NoCollapse);

    // ----- Stats ---------------------------------------------------------
    if (ImGui::CollapsingHeader("Stats", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("tick           : %llu", static_cast<unsigned long long>(snap.tick));
        ImGui::Text("live neurons   : %u",   snap.stats.live_neurons);
        ImGui::Text("edges          : %u",   snap.stats.edge_count);
        ImGui::Text("mean strength  : %.3f", snap.stats.mean_strength);
        ImGui::Text("largest CC     : %u",   snap.stats.largest_cc);
    }

    // ----- Controls ------------------------------------------------------
    if (ImGui::CollapsingHeader("Controls", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (state.paused) {
            if (ImGui::Button("Resume")) {
                state.paused = false;
                bridge.send(CmdResume{});
            }
        } else {
            if (ImGui::Button("Pause")) {
                state.paused = true;
                bridge.send(CmdPause{});
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Step")) {
            bridge.send(CmdStep{});
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset")) {
            bridge.send(CmdReset{});
        }

        if (ImGui::SliderFloat("ticks/sec", &state.tick_rate_hz, 1.0f, 10000.0f,
                               "%.0f", ImGuiSliderFlags_Logarithmic)) {
            bridge.send(CmdSetTickRate{state.tick_rate_hz});
        }

        if (ImGui::Button("Load input bytes...")) {
            wants_file = true;
        }
    }

    // ----- Render options -----------------------------------------------
    if (ImGui::CollapsingHeader("Render")) {
        ImGui::Checkbox("draw edges",     &state.render_opts.draw_edges);
        ImGui::Checkbox("draw neurons",   &state.render_opts.draw_neurons);
        ImGui::SliderFloat("neuron radius", &state.render_opts.neuron_radius, 0.05f, 0.50f);
        ImGui::SliderFloat("edge alpha",    &state.render_opts.edge_alpha_scale, 0.1f, 2.0f);
        ImGui::SliderFloat("edge min thickness", &state.render_opts.edge_thickness_min, 0.01f, 0.20f);
        ImGui::SliderFloat("edge max thickness", &state.render_opts.edge_thickness_max, 0.05f, 0.60f);
        if (state.render_opts.edge_thickness_max < state.render_opts.edge_thickness_min) {
            state.render_opts.edge_thickness_max = state.render_opts.edge_thickness_min;
        }
    }

    // ----- Output stream -----------------------------------------------
    if (ImGui::CollapsingHeader("Output stream", ImGuiTreeNodeFlags_DefaultOpen)) {
        const float line_h = ImGui::GetTextLineHeightWithSpacing();
        const float h = line_h * 9.0f + 4.0f;  // 8 lines + current + a little padding
        ImGui::BeginChild("output_text",
                          ImVec2(0, h),
                          true,
                          ImGuiWindowFlags_HorizontalScrollbar);
        if (snap.output_lines.empty() && snap.output_current.empty()) {
            ImGui::TextDisabled("(no output yet)");
        } else {
            for (const auto& line : snap.output_lines) {
                ImGui::TextUnformatted(line.c_str());
            }
            // Show the still-filling current line with a trailing cursor.
            if (!snap.output_current.empty()) {
                ImGui::Text("%s_", snap.output_current.c_str());
            } else {
                ImGui::TextUnformatted("_");
            }
        }
        ImGui::EndChild();
    }

    // ----- History plots ------------------------------------------------
    if (ImGui::CollapsingHeader("History")) {
        state.edge_history     .push(static_cast<float>(snap.stats.edge_count));
        state.strength_history .push(snap.stats.mean_strength);
        state.cc_history       .push(static_cast<float>(snap.stats.largest_cc));

        float buf[600];
        std::size_t n;

        n = state.edge_history.copyOrdered(buf);
        ImGui::PlotLines("edges", buf, static_cast<int>(n), 0, nullptr,
                         0.0f, FLT_MAX, ImVec2(0, 60));
        n = state.strength_history.copyOrdered(buf);
        ImGui::PlotLines("mean str", buf, static_cast<int>(n), 0, nullptr,
                         0.0f, 1.0f, ImVec2(0, 60));
        n = state.cc_history.copyOrdered(buf);
        ImGui::PlotLines("largest CC", buf, static_cast<int>(n), 0, nullptr,
                         0.0f, FLT_MAX, ImVec2(0, 60));
    }

    ImGui::End();
    return wants_file;
}

}  // namespace nk::viz
