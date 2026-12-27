#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>

namespace demoscene {

/**
 * @brief 3D Concentric Ring Dot Tunnel Fly-Through.
 *
 * Origin: dottunnel.cpp & dottunnel2.cpp by Johan Gardhage (Demoresearch).
 *
 * Demonstrates:
 * - 48 concentric circular rings of glowing dots receding into deep perspective.
 * - Continuous forward flight camera with seamless ring recycling.
 * - Compound harmonic Lissajous camera sway and spiral twist.
 * - Depth-cued perspective particle splatting and dynamic color banking.
 */
class dot_tunnel_effect final : public effect_base {
public:
    dot_tunnel_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    static constexpr int num_rings = 48;
    static constexpr int dots_per_ring = 64;

    void init_palette();
    void init_ring_coords();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::array<float, dots_per_ring> m_cos_table{};
    std::array<float, dots_per_ring> m_sin_table{};

    int m_theme = 0; // 0=Cyber Neon, 1=Emerald Matrix, 2=Solar Amber, 3=Deep Space Ice
    bool m_spiral_twist = true;

    float m_flight_z = 0.0f;
    float m_flight_speed = 28.0f;
    float m_sway_amp = 1.0f;
    float m_time = 0.0f;
};

} // namespace demoscene
