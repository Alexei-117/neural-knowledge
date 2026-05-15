#pragma once

#include <array>

namespace nk::viz {

// 2D orthographic camera. World units are grid cells.
class Camera {
public:
    void setViewport(int width_px, int height_px) noexcept;
    void resetToFit(int grid_width_cells, int grid_height_cells) noexcept;

    // Pan/zoom controls in pixel space.
    void panPixels(double dx_px, double dy_px) noexcept;
    void zoomAtPixel(double cursor_x_px, double cursor_y_px, float factor) noexcept;

    // Returns a 4x4 column-major orthographic matrix.
    std::array<float, 16> matrix() const noexcept;

    // World-space window center and half-extent (in world units).
    float centerX() const noexcept { return center_x_; }
    float centerY() const noexcept { return center_y_; }
    float halfW()   const noexcept;
    float halfH()   const noexcept;

private:
    int   viewport_w_ = 1;
    int   viewport_h_ = 1;
    float center_x_   = 0.0f;
    float center_y_   = 0.0f;
    float zoom_       = 1.0f;       // world units across viewport_w_ pixels
    // World units across the viewport at zoom_ = 1.
    float baseline_world_w_ = 100.0f;
};

}  // namespace nk::viz
