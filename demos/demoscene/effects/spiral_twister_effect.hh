#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/angles/radian.hh>
#include <euler/complex/complex.hh>

namespace demoscene {

/**
 * @brief Reconstruction and expansion of Bas van Gaalen's Spiral effects (SPIRAL.PAS / SCR_SPRL.PAS).
 *
 * Demonstrates:
 * - 3D Gouraud-shaded twisting column (classic demoscene twister) with harmonic wobbles.
 * - Archimedean polar spiral vortex evaluated via euler::complex<float>.
 * - Amiga-style sine ribbon with a cylindrical shading profile.
 * - Switchable palette themes and real-time shading.
 */
class spiral_twister_effect final : public effect_base {
public:
    spiral_twister_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void render_twister_column();
    void render_polar_spiral();
    void render_sine_ribbon();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    float m_time = 0.0f;
    float m_rot_speed = 2.4f;
    float m_twist_rate = 0.035f;

    int m_mode = 0;         // 0 = 3D Twister Column, 1 = Polar Spiral Vortex, 2 = Amiga Sine Ribbon
    int m_palette_theme = 0; // 0 = Amiga Copper Rainbow, 1 = Cyberpunk Neon, 2 = Solar Flame
};

} // namespace demoscene
