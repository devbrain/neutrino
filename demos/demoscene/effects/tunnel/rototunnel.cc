#include "tunnels.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/tunnel_texture.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Textured 3D Cylinder Tunnel with Lissajous Flight and Depth Fog.
 *
 * Origin: the gallery's own, not a port, after Johan Gardhage's rototunnel.cpp (retro-demoeffects).
 *
 * Demonstrates:
 * - Cylindrical polar texture mapping: u = (θ / π) · W_tex, v = (D / r) + speed·t.
 * - Dynamic Lissajous camera sway simulating 3D flight through a winding tube.
 * - 1/z distance attenuation and linear depth fog.
 * - Seamless 256x256 procedural textures (Checkered Stone, Cyber Hex, Organic Ribs).
 */
class rototunnel final : public canvas_effect {
public:
    rototunnel();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "u = (atan2(dy, dx)/π)·W + roll·t; v = (D / √(dx²+dy²)) + spd·t";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "rototunnel.cpp: polar coordinate textured 3D cylinder tunnel with Lissajous camera sway and depth fog.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void generate_texture(int pattern_idx);

    std::vector <std::uint8_t> m_texture;

    euler::point2 <float> m_cam{160.0f, 100.0f}; // the vanishing point on the screen
    float m_speed = 120.0f;
    float m_roll_speed = 0.5f;
    float m_tunnel_pos = 0.0f;
    float m_tunnel_rot = 0.0f;

    int m_pattern_idx = 0; // 0 = Stone Checker, 1 = Cyber Hex, 2 = Organic Ribs
    int m_color_theme = 0; // 0 = Amber / Flame, 1 = Cyan / Azure, 2 = Toxic Neon
};

} // namespace

rototunnel::rototunnel()
{
    reset();
}

void rototunnel::generate_texture(int pattern_idx) {
    m_texture = tunnel_texture::make(pattern_idx);
}

void rototunnel::init_palette() {
    const auto colors = tunnel_texture::palette(m_color_theme);
    for (std::size_t i = 0; i < colors.size(); ++i) {
        canvas().set_palette_color(static_cast <int>(i), colors[i]);
    }
}

void rototunnel::reset() {
    m_color_theme = 0;
    init_palette();
    canvas().clear(0);
    m_cam = euler::point2 <float>{160.0f, 100.0f};
    m_speed = 120.0f;
    m_roll_speed = 0.5f;
    m_tunnel_pos = 0.0f;
    m_tunnel_rot = 0.0f;
    reset_time();
    m_pattern_idx = 0;
    generate_texture(0);
}

void rototunnel::step(float delta, const neutrino::input_snapshot& in) {
    // Both are read through the texture's 256 texels, the roll at 40 texels a unit, so each wraps
    // by one texture's worth
    m_tunnel_pos = euler::mod(m_tunnel_pos + m_speed * delta, 256.0f);
    m_tunnel_rot = euler::mod(m_tunnel_rot + m_roll_speed * delta, 256.0f / 40.0f);

    // Lissajous camera sway through tunnel interior
    constexpr orbit_params sway{.x = {.centre = 160.0f, .amplitude = 48.0f, .rate = 1.3f, .shape = wave::cosine},
                                .y = {.centre = 100.0f, .amplitude = 32.0f, .rate = 1.9f}};
    m_cam = orbit(time(), sway);

    // Controls
    m_speed = euler::clamp(
        m_speed + 80.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 20.0f, 300.0f);
    m_roll_speed = euler::clamp(
        m_roll_speed + 1.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), -8.0f, 8.0f);

    if (in.pressed(neutrino::key::p)) {
        m_pattern_idx = cycle(m_pattern_idx, 3);
        generate_texture(m_pattern_idx);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, 3);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void rototunnel::draw() {
    const std::uint8_t* tex = m_texture.data();

    constexpr float two_pi = euler::constants <float>::two_pi;
    constexpr float angle_scale = 256.0f / two_pi;
    constexpr float tunnel_depth_c = 4200.0f;

    const euler::point2 <float> cam = m_cam;

    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [&](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d = euler::point2 <float>{static_cast <float>(x), static_cast <float>(y)} - cam;
            const float r2 = euler::length_squared(d);

            if (r2 < 4.0f) {
                return 0; // Vanishing point center
            }

            const float r = euler::sqrt(r2);
            const float angle = euler::atan2(d.y(), d.x()).value();

            // Polar coordinates
            const float u = (angle + euler::constants <float>::pi) * angle_scale + m_tunnel_rot * 40.0f;
            const float v = (tunnel_depth_c / r) + m_tunnel_pos;

            const int iu = static_cast <int>(euler::floor(u)) & 255;
            const int iv = static_cast <int>(euler::floor(v)) & 255;

            std::uint8_t col = tex[(iv << 8) | iu];

            // Linear depth fog towards center
            const float fog = euler::saturate((r - 6.0f) / 55.0f);
            col = static_cast <std::uint8_t>(static_cast <float>(col) * fog);

            return col;
        });
    }
}

std::unique_ptr <effect_base> make_rototunnel() {
    return std::make_unique <rototunnel>();
}

} // namespace demoscene
