#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <euler/angles/radian.hh>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's multi-wave Plasma (PLASMA1.PAS).
 *
 * Demonstrates:
 * - 2D wave superposition combining Cartesian and circular trigonometric fields.
 * - Genuine 1990s hardware palette cycling: rotating palette entries 1..255 in the DAC registers.
 * - euler::radian phase animation.
 */
class plasma_effect final : public effect_base {
public:
    plasma_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void rebuild_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    euler::radian<float> m_phase_x{0.0f};
    euler::radian<float> m_phase_y{0.0f};
    euler::radian<float> m_phase_rad{0.0f};

    int m_cycle_speed = 2;
    bool m_cycling_enabled = true;
};

} // namespace demoscene
