#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>

namespace demoscene {

/**
 * @brief 3D Fractal Landscape Flight Simulator.
 *
 * Origin: SCAPE.PAS & SCAPE2.PAS by Bas van Gaalen (Holland, 1994).
 *
 * Demonstrates:
 * - Iterative diamond-square midpoint displacement 2D fractal heightmap generation.
 * - Real-time perspective voxel raymarch / column projection with horizon buffer occlusion.
 * - Interactive 3D flight camera controls (pitch, yaw, speed, altitude).
 * - Altitude color zoning: deep water, sand shoreline, green valleys, rocky ridges, snow peaks.
 * - Distance fog atmospheric attenuation.
 */
class fractal_landscape_effect final : public effect_base {
public:
    fractal_landscape_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    static constexpr int map_size = 256;
    static constexpr int map_mask = map_size - 1;

    void init_palette();
    void generate_terrain();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::array<uint8_t, map_size * map_size> m_heightmap{};

    // Flight camera
    float m_cam_x = 0.0f;
    float m_cam_y = 0.0f;
    float m_cam_z = 95.0f;
    float m_cam_yaw = 0.0f;
    float m_cam_pitch = 0.0f;
    float m_speed = 35.0f;
    float m_time = 0.0f;

    uint32_t m_rng_state = 123456789;
    uint32_t rand_u32();
    float rand_f();
};

} // namespace demoscene
