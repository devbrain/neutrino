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
 * @brief A tunnel: each pixel reads a texture at its angle round the vanishing point and at a
 *        depth of a constant over its distance from it.
 *
 * Down a cylinder, the pixel at angle θ round the vanishing point and r from it sees the wall at
 * angle θ and at a depth that grows as 1 / r. So each pixel reads the 256x256 texture at
 * u = (θ + π)·256/2π and v = 4200 / r, both wrapped to 256; adding to u rolls the tunnel and
 * adding to v flies down it. The texel's index is scaled by (r - 6) / 55 below r = 61, a fog that
 * darkens the far end, as the palette runs from near black at 0 to white. The vanishing point
 * sways on a Lissajous path, 160 + 48·cos 1.3t and 100 + 32·sin 1.9t, so the tunnel seems to wind;
 * within 2 pixels of it the screen is black.
 *
 * After: the gallery's own, after the idea of Johan Gardhage's rototunnel.cpp (retro-demoeffects);
 * not a translation. P changes the texture (a stone checkerboard, a hexagon grid, ribs), C the
 * colours (amber, azure, green), Up and Down the speed, Left and Right the roll, and R starts over.
 * plasma_tunnel reads the same angle and depth from a table made once; here the vanishing point
 * moves, so each frame works them out again.
 */
class rototunnel final : public canvas_effect {
public:
    rototunnel();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "u = (atan2(dy, dx)/π)·W + roll·t; v = (D / √(dx²+dy²)) + spd·t";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own cylinder tunnel: a texture read by each pixel's angle and distance from a "
               "swaying vanishing point, darker toward its far end.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void generate_texture(int pattern_idx);

    std::vector <std::uint8_t> m_texture;

    euler::point2 <float> m_vanishing_point{160.0f, 100.0f}; // the vanishing point on the screen
    float m_speed = 120.0f;
    float m_roll_speed = 0.5f;
    float m_depth = 0.0f;
    float m_roll = 0.0f;

    int m_pattern_idx = 0; // 0 a stone checkerboard, 1 a hexagon grid, 2 ribs
    int m_color_theme = 0; // 0 amber, 1 azure, 2 green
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
    m_vanishing_point = euler::point2 <float>{160.0f, 100.0f};
    m_speed = 120.0f;
    m_roll_speed = 0.5f;
    m_depth = 0.0f;
    m_roll = 0.0f;
    reset_time();
    m_pattern_idx = 0;
    generate_texture(0);
}

void rototunnel::step(float delta, const neutrino::input_snapshot& in) {
    // Both are read through the texture's 256 texels, the roll at 40 texels a unit, so each wraps
    // by one texture's worth
    m_depth = euler::mod(m_depth + m_speed * delta, 256.0f);
    m_roll = euler::mod(m_roll + m_roll_speed * delta, 256.0f / 40.0f);

    // The vanishing point's sway, a Lissajous path
    constexpr orbit_params sway{.x = {.centre = 160.0f, .amplitude = 48.0f, .rate = 1.3f, .shape = wave::cosine},
                                .y = {.centre = 100.0f, .amplitude = 32.0f, .rate = 1.9f}};
    m_vanishing_point = orbit(time(), sway);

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

    const euler::point2 <float> cam = m_vanishing_point;

    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [&](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d = euler::point2 <float>{static_cast <float>(x), static_cast <float>(y)} - cam;
            const float r2 = euler::length_squared(d);

            if (r2 < 4.0f) {
                return 0; // the vanishing point
            }

            const float r = euler::sqrt(r2);
            const float angle = euler::atan2(d.y(), d.x()).value();

            // The wall's angle and depth under the pixel
            const float u = (angle + euler::constants <float>::pi) * angle_scale + m_roll * 40.0f;
            const float v = (tunnel_depth_c / r) + m_depth;

            const int iu = static_cast <int>(euler::floor(u)) & 255;
            const int iv = static_cast <int>(euler::floor(v)) & 255;

            std::uint8_t col = tex[(iv << 8) | iu];

            // Fog, darker toward the vanishing point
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
