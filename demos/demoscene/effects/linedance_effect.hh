#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/vector/vector.hh>

namespace demoscene {

/**
 * @brief Dynamic Vector Line Dancing, Harmonic Spring Chains & Kaleidoscopic Ribbons.
 *
 * Origin: Classic demoscene vector effect (Johan Gardhage / linedance3.cpp).
 *
 * Demonstrates:
 * - 180-node harmonic damped spring chain: P_i = (P_i + P_{i-1}) / (2 + k/N).
 * - Multi-frequency Lissajous orbital driving attractor.
 * - 4-way and 8-way kaleidoscopic planar mirror symmetry.
 * - CRT phosphor persistence decay and luminous line rasterization.
 */
class linedance_effect final : public effect_base {
public:
    linedance_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    static constexpr size_t chain_nodes = 180;
    std::vector<euler::vec2<float>> m_points;

    int m_mode = 0;          // 0 = 4-Way Kaleidoscope, 1 = 8-Way Mandala, 2 = Dual Ribbon DNA
    int m_theme = 0;         // 0 = Electric Cyan, 1 = Sunset Flame, 2 = Aurora Emerald, 3 = Amiga Copper
    bool m_motion_blur = true;

    float m_damping = 0.85f;
    float m_time = 0.0f;
};

} // namespace demoscene
