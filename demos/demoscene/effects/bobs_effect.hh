#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <euler/angles/radian.hh>
#include <euler/vector/vector.hh>
#include <neutrino/random.hh>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's Shaded Bobs (SHADEBOB.PAS).
 *
 * Demonstrates:
 * - Pixel accumulation buffer: buffer[p] = (buffer[p] + stamp[u, v]) mod 64.
 * - Multi-harmonic Lissajous orbits creating interwoven ribbon filaments.
 * - Modern euler::radian angle accumulation.
 * - Interactive trail decay and speed tuning.
 */
class bobs_effect final : public effect_base {
public:
    bobs_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void stamp_bob(int center_x, int center_y);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    euler::radian<float> m_phase_a{0.0f};
    euler::radian<float> m_phase_b{1.2f};
    euler::radian<float> m_phase_c{2.4f};
    euler::radian<float> m_phase_d{3.6f};

    float m_speed = 1.0f;
    bool m_decay_enabled = false;
    neutrino::random_generator m_rng{1994}; // the same fade every run
};

} // namespace demoscene
