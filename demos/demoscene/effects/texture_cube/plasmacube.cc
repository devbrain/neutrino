#include "texture_cubes.hh"
#include "../../retro_assets.hh"
#include "../../retro_model.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief plasmacube.cpp by Johan Gardhage (retro-demoeffects): a cube turning about three axes,
 *        its faces mapped with a 256x256 plasma redrawn every frame.
 *
 * Each frame the plasma's phase moves on by 200 a second, taken in whole steps round 720, and
 * the texture is the product of a row's and a column's sum of three sines, as a byte. Then the
 * RETRO model -- the cube of twelve triangles -- turns on by 2 radians a second about x, y and
 * z, is projected, and its faces towards the viewer are mapped far to near on a screen cleared
 * each frame. The palette runs from black up through red, yellow and white and back down
 * through cyan and blue. The product, some 5000, does not fit a byte, which C leaves undefined;
 * it is the low byte of its integer, as the x86 build gives.
 */
class plasmacube final : public screen_effect {
public:
    plasmacube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "texel(x, y) = (75 + Σ sin rows)·(75 + Σ sin columns) mod 256, phase += 200/s";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "plasmacube.cpp: a cube turning, its faces mapped with a plasma redrawn every frame.";
    }

private:
    static constexpr int plasma_frames = 720;
    static constexpr int sine_values = 1800;
    static constexpr int texture_width = 256;
    static constexpr int texture_height = 256;

    void frame() override;

    std::array <float, sine_values> m_sin{};
    std::array <std::uint8_t, texture_width * texture_height> m_image{};
    retro_model m_model = retro_model::load(retro_assets::cube_obj);
    float m_framecounter = 0;
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

plasmacube::plasmacube()
    : screen_effect(retro_320x240, frame_start::clear) {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    const auto set = [this, &r, &g, &b](int i) {
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>(r * 4),
                                                      static_cast <std::uint8_t>(g * 4),
                                                      static_cast <std::uint8_t>(b * 4)));
    };
    for (int i = 0; i < 256; ++i) {
        screen().set_palette_color(i, neutrino::color(0, 0, 0));
    }
    for (int i = 0; i < 42; ++i) {
        set(i);
        ++r;
    }
    for (int i = 42; i < 84; ++i) {
        set(i);
        ++g;
    }
    for (int i = 84; i < 126; ++i) {
        set(i);
        ++b;
    }
    for (int i = 126; i < 168; ++i) {
        set(i);
        --r;
    }
    for (int i = 168; i < 210; ++i) {
        set(i);
        --g;
    }
    for (int i = 210; i < 252; ++i) {
        set(i);
        --b;
    }
    for (std::size_t i = 0; i < m_sin.size(); ++i) {
        m_sin[i] = static_cast <float>(std::sin(static_cast <double>(i) * std::numbers::pi / 180));
    }
}

void plasmacube::frame() {
    const double deltatime = retro_deltatime(time());
    m_framecounter = static_cast <float>(static_cast <double>(m_framecounter) + deltatime * 200);
    // WRAP: the counter as an unsigned integer, round the plasma's frames
    const auto f = static_cast <std::size_t>(static_cast <unsigned>(m_framecounter) % plasma_frames);
    for (std::size_t y = 0; y < texture_height; ++y) {
        const float yc = 75 + m_sin[y + f * 2] * 2 + m_sin[y * 2 + f / 2] + m_sin[y + f] * 2;
        for (std::size_t x = 0; x < texture_width; ++x) {
            const float xc = 75 + m_sin[x * 2 + f / 2] + m_sin[x + f * 2] + m_sin[x / 2 + f] * 2;
            m_image[y * texture_width + x] = static_cast <std::uint8_t>(static_cast <int>(yc * xc));
        }
    }
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_texture(screen().pixels(), m_image);
}

} // namespace

std::unique_ptr <effect_base> make_plasmacube() {
    return std::make_unique <plasmacube>();
}

} // namespace demoscene
