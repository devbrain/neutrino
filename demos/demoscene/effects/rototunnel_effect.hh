#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/vector/vector.hh>

namespace demoscene {

/**
 * @brief Textured 3D Cylinder Tunnel with Lissajous Flight and Depth Fog.
 *
 * Origin: Classic 1990s demoscene effect (retro-demoeffects & oldskewlish).
 *
 * Demonstrates:
 * - Cylindrical polar texture mapping: u = (θ / π) · W_tex, v = (D / r) + speed·t.
 * - Dynamic Lissajous camera sway simulating 3D flight through a winding tube.
 * - 1/z distance attenuation and linear depth fog.
 * - Seamless 256x256 procedural textures (Checkered Stone, Cyber Hex, Organic Ribs).
 */
class rototunnel_effect final : public effect_base {
public:
    rototunnel_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_texture(int pattern_idx);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<uint8_t> m_texture;

    float m_cam_x = 160.0f;
    float m_cam_y = 100.0f;
    float m_speed = 120.0f;
    float m_roll_speed = 0.5f;
    float m_tunnel_pos = 0.0f;
    float m_tunnel_rot = 0.0f;
    float m_time = 0.0f;

    int m_pattern_idx = 0; // 0 = Stone Checker, 1 = Cyber Hex, 2 = Organic Ribs
    int m_color_theme = 0; // 0 = Amber / Flame, 1 = Cyan / Azure, 2 = Toxic Neon
};

} // namespace demoscene
