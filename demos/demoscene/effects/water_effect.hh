#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/vector/vector.hh>
#include <neutrino/random.hh>

namespace demoscene {

/**
 * @brief 2D Wave Equation Fluid Simulation with Optical Caustics and Refraction.
 *
 * Origin: Classic 1990s demo effect (Tran / Renaissance, popularized in retro-demoeffects).
 *
 * Demonstrates:
 * - Numerical integration of 2D discrete wave equation: h_{t+1} = (Σ h_neighbors / 2 - h_{t-1}) · damping.
 * - Real-time surface gradient normals ∇h and Snell's law optical refraction ray-bending.
 * - Procedural pool mosaic background with dynamic caustic light refraction.
 * - Interactive rain drops, viscosity controls, and fluid themes.
 */
class water_effect final : public effect_base {
public:
    water_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_background();
    void drop_splash(int x, int y, float depth, int radius);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<float> m_height1;
    std::vector<float> m_height2;
    std::vector<uint8_t> m_background;

    float m_damping = 0.985f;
    float m_refraction = 16.0f;
    float m_ripple_x = 160.0f;
    float m_ripple_y = 100.0f;
    float m_time = 0.0f;
    int m_theme = 0; // 0 = Azure Pool, 1 = Emerald Lagoon, 2 = Molten Lava
    neutrino::random_generator m_rng{1994}; // the same raindrops every run
};

} // namespace demoscene
