#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <euler/angles/radian.hh>
#include <euler/vector/vector.hh>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's iconic Wormhole effect (WORMHOLE.PAS).
 *
 * Demonstrates:
 * - Concentric polar circle extrusion along harmonic Lissajous orbits.
 * - Modern euler::radian<float> angle arithmetic replacing integer trig tables.
 * - Depth-cued palette gradients on a Mode 13h canvas.
 */
class wormhole_effect final : public effect_base {
public:
    wormhole_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    euler::radian<float> m_phase_x{0.0f};
    euler::radian<float> m_phase_y{0.0f};
    float m_speed = 1.0f;
    float m_sway_amp_x = 60.0f;
    float m_sway_amp_y = 45.0f;
};

} // namespace demoscene
