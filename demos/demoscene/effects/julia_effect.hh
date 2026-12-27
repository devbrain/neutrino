#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <euler/complex/complex.hh>
#include <string_view>
#include <vector>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's Julia Fractal (FRACTAL3.PAS / FRACZOOM.PAS).
 *
 * Demonstrates:
 * - Real-time complex dynamics z_{n+1} = z_n^2 + c using euler::complex<float>.
 * - Interactive complex plane panning and smooth exponential zooming.
 * - Dynamic parameter morphing c(t) generating hypnotic continuous geometric transformations.
 * - In-place VGA DAC palette cycling for zero-overhead animation.
 */
class julia_effect final : public effect_base {
public:
    julia_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    float m_center_x = 0.0f;
    float m_center_y = 0.0f;
    float m_zoom = 1.0f;

    // Complex parameter c = cr + i * ci
    euler::complex<float> m_c{-0.7f, 0.27015f};

    bool m_animating_c = true;
    float m_orbit_time = 0.0f;
    float m_palette_timer = 0.0f;

    static constexpr int max_iterations = 48;
};

} // namespace demoscene
