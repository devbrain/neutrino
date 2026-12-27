#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <numbers>
#include <vector>

namespace demoscene {

/**
 * @brief Reconstruction of the Comanche-style Voxel Space engine (VOXEL.PAS).
 *
 * Demonstrates:
 * - Procedural heightfield (multi-octave sinusoidal synthesis).
 * - Front-to-back raymarched 3D terrain projection.
 * - 1D vertical occlusion horizon buffer (oldy[320]) preventing overdraw.
 * - Interactive flight controls (altitude, heading, speed).
 */
class voxel_effect final : public effect_base {
public:
    voxel_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void generate_heightmap();
    [[nodiscard]] float sample_height(float x, float y) const noexcept;

    static constexpr int map_size = 256;
    static constexpr int map_mask = map_size - 1;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::vector<uint8_t> m_heightmap;

    float m_cam_x = 128.0f;
    float m_cam_y = 0.0f;
    float m_cam_altitude = 35.0f;
    float m_cam_angle = std::numbers::pi_v<float> / 2.0f; // facing +Y
    float m_speed = 45.0f;
};

} // namespace demoscene
