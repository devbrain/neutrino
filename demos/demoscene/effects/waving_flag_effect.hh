#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>

namespace demoscene {

/**
 * @brief 3D Waving Cloth & Dot Flag Physics Simulator.
 *
 * Origin: dotflag.cpp by Johan Gardhage (Demoresearch).
 *
 * Demonstrates:
 * - 4,000-node 2D/3D lattice mesh simulating cloth aerodynamics and billowing wind.
 * - Compound traveling wave equations across u and v: z = A·sin(k1·u - ω·t) + B·cos(k2·v + φ).
 * - Specular crest highlighting and perspective 3D depth cues.
 * - 4 flag patterns: Swedish Flag (original homage), Jolly Roger, Demoscene Banner, Holographic Pride.
 */
class waving_flag_effect final : public effect_base {
public:
    waving_flag_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    static constexpr int flag_cols = 80;
    static constexpr int flag_rows = 50;
    static constexpr int num_particles = flag_cols * flag_rows;

    struct Particle {
        float base_x;
        float base_y;
        uint8_t color[4]; // Colors for 4 flag themes
    };

    void init_palette();
    void build_flag();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::vector<Particle> m_particles;

    int m_flag_theme = 0; // 0=Swedish Flag, 1=Jolly Roger, 2=Demoscene, 3=Holographic
    float m_wave_amp = 22.0f;
    float m_wind_speed = 3.5f;
    float m_time = 0.0f;
};

} // namespace demoscene
