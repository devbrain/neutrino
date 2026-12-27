#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <euler/angles/radian.hh>
#include <vector>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's 2D Sine Texture Mapper (SINMAP.PAS).
 *
 * Demonstrates:
 * - Real-time 2D grid deformation using compound sinusoidal displacement fields.
 * - Dynamic texture mapping with inverse mesh warping.
 * - Authentic 1994 striped Dutch flag / retro demoscene checkerboard patterns.
 * - Parameterized wave harmonics and amplitude modulation.
 */
class sinmap_effect final : public effect_base {
public:
    sinmap_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_texture_pattern();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    static constexpr int tex_w = 160;
    static constexpr int tex_h = 100;
    std::vector<uint8_t> m_texture;

    float m_time = 0.0f;
    float m_amp_x = 18.0f;
    float m_amp_y = 14.0f;
    float m_freq = 1.0f;
    int m_pattern_mode = 0; // 0 = Dutch Tri-color Flag, 1 = Demoscene Checkerboard, 2 = Concentric Vortex
};

} // namespace demoscene
