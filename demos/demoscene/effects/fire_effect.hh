#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>
#include <neutrino/random.hh>

namespace demoscene {

/**
 * @brief Reconstruction of classic DOS/Demoscene Fire cellular automata (3D_FCUBE.PAS / Fast Fire).
 *
 * Demonstrates:
 * - Upward thermal convection simulation with 4-neighborhood dissipation averaging.
 * - Dynamic wind deflection and cooling decay parameterization.
 * - Classic 256-color heat palette (Black -> Red -> Yellow -> White).
 * - Interactive spark ignition and combustion emitters.
 */
class fire_effect final : public effect_base {
public:
    fire_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void step_simulation();
    void seed_fuel();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::array<uint8_t, screen_pixel_count> m_fire_buffer{};

    int m_wind = 0;              // Wind offset (-2 to +2 pixels shift)
    int m_cooling = 2;           // Heat loss per convection step
    int m_emitter_mode = 0;      // 0 = Full floor inferno, 1 = Center pyre, 2 = Dancing torches
    float m_sim_timer = 0.0f;
    float m_time = 0.0f;
    bool m_burst_active = false;
    float m_burst_timer = 0.0f;

    neutrino::random_generator m_rng{1337};
};

} // namespace demoscene
