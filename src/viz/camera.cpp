#include "camera.hpp"

#include <algorithm>

namespace nk::viz {

void Camera::setViewport(int width_px, int height_px) noexcept {
    viewport_w_ = std::max(1, width_px);
    viewport_h_ = std::max(1, height_px);
}

void Camera::resetToFit(int grid_w, int grid_h) noexcept {
    const float gw = static_cast<float>(std::max(1, grid_w));
    const float gh = static_cast<float>(std::max(1, grid_h));
    center_x_ = gw * 0.5f;
    center_y_ = gh * 0.5f;
    // Choose baseline so the entire grid fits in the viewport with 10% padding.
    const float aspect = static_cast<float>(viewport_w_) / static_cast<float>(viewport_h_);
    const float view_w_for_w = gw * 1.10f;
    const float view_w_for_h = gh * 1.10f * aspect;
    baseline_world_w_ = std::max(view_w_for_w, view_w_for_h);
    zoom_ = 1.0f;
}

float Camera::halfW() const noexcept {
    return 0.5f * baseline_world_w_ / std::max(0.0001f, zoom_);
}

float Camera::halfH() const noexcept {
    const float aspect = static_cast<float>(viewport_h_) / static_cast<float>(viewport_w_);
    return halfW() * aspect;
}

void Camera::panPixels(double dx_px, double dy_px) noexcept {
    const float world_per_pixel = (2.0f * halfW()) / static_cast<float>(viewport_w_);
    center_x_ -= static_cast<float>(dx_px) * world_per_pixel;
    center_y_ -= static_cast<float>(dy_px) * world_per_pixel;
}

void Camera::zoomAtPixel(double cursor_x_px, double cursor_y_px, float factor) noexcept {
    // Convert cursor to world before, change zoom, then re-anchor center so
    // the cursor stays on the same world point.
    const float w_per_px_before = (2.0f * halfW()) / static_cast<float>(viewport_w_);
    const float wx = center_x_
        + (static_cast<float>(cursor_x_px) - 0.5f * static_cast<float>(viewport_w_)) * w_per_px_before;
    const float wy = center_y_
        + (static_cast<float>(cursor_y_px) - 0.5f * static_cast<float>(viewport_h_)) * w_per_px_before;

    zoom_ = std::clamp(zoom_ * factor, 0.1f, 20.0f);

    const float w_per_px_after = (2.0f * halfW()) / static_cast<float>(viewport_w_);
    center_x_ = wx
        - (static_cast<float>(cursor_x_px) - 0.5f * static_cast<float>(viewport_w_)) * w_per_px_after;
    center_y_ = wy
        - (static_cast<float>(cursor_y_px) - 0.5f * static_cast<float>(viewport_h_)) * w_per_px_after;
}

std::array<float, 16> Camera::matrix() const noexcept {
    const float hw = halfW();
    const float hh = halfH();
    const float l = center_x_ - hw;
    const float r = center_x_ + hw;
    // Note: y in our world points DOWN to match grid row ordering. The
    // orthographic matrix maps top=center_y - hh, bottom=center_y + hh.
    const float t = center_y_ - hh;
    const float b = center_y_ + hh;

    std::array<float, 16> m{};
    m[0]  = 2.0f / (r - l);
    m[5]  = 2.0f / (t - b);
    m[10] = -1.0f;
    m[12] = -(r + l) / (r - l);
    m[13] = -(t + b) / (t - b);
    m[15] = 1.0f;
    return m;
}

}  // namespace nk::viz
