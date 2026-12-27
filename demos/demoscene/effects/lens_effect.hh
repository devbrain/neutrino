#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/angles/radian.hh>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's Spherical Refraction Lens (LENS.PAS).
 *
 * Demonstrates:
 * - 2.5D optical refraction simulation via hemispherical displacement fields.
 * - Displacement calculation: z = √(R² - x² - y²); offset = 0.45 · (R - z).
 * - Interactive lens positioning and automated harmonic bouncing.
 */
class lens_effect final : public effect_base {
public:
    lens_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void precompute_lens();
    void build_background();

    static constexpr int radius = 32;
    static constexpr int diameter = radius * 2;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::vector<int8_t> m_displacement_map; // diameter x diameter (Δx, Δy) pairs
    std::vector<uint8_t> m_background;      // (320 x 200)

    float m_lens_x = 160.0f;
    float m_lens_y = 100.0f;
    euler::radian<float> m_bounce_phase_x{0.0f};
    euler::radian<float> m_bounce_phase_y{1.5f};
    bool m_auto_bounce = true;
};

} // namespace demoscene
