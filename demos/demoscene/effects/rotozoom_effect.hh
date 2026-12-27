#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/vector/vector.hh>
#include <euler/angles/radian.hh>

namespace demoscene {

/**
 * @brief Affine Texture Rotozoomer and Infinite Plane Rotation.
 *
 * Origin: Iconic 1990s demoscene effect (retro-demoeffects / oldskewlish).
 *
 * Demonstrates:
 * - 2D affine coordinate transformations: (u, v) = R(θ) · (x, y) / zoom + offset.
 * - Constant differential scanline stepping (Δu_x, Δv_x) for ultra-fast texture sampling.
 * - Procedural 256x256 seamless power-of-two tiled textures.
 * - Dynamic continuous rotation, multi-scale harmonic zoom, and panning.
 */
class rotozoom_effect final : public effect_base {
public:
    rotozoom_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_texture(int pattern_idx);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<uint8_t> m_texture;

    float m_angle = 0.0f;
    float m_rot_speed = 0.8f;
    float m_zoom = 1.0f;
    float m_pos_u = 0.0f;
    float m_pos_v = 0.0f;
    float m_time = 0.0f;

    int m_pattern_idx = 0; // 0 = Checker Rosette, 1 = Cyber Circuit, 2 = Geometric Labyrinth
    int m_color_theme = 0; // 0 = Copper Spectrum, 1 = Synthwave Neon, 2 = Electric Lime
};

} // namespace demoscene
