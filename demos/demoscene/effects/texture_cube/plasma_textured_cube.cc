#include "texture_cubes.hh"
#include "cube_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A turning cube whose faces are mapped with a plasma redrawn every frame.
 *
 * A frame first redraws the 256x256 texture: a row's value is 75 plus three sines of the row, a
 * column's 75 plus three sines of the column, each sine moving at its own speed with the phase f,
 * and a texel is the low byte of their product, some 5000 to 6000, so the colours wrap several
 * times across a face. Then the cube of twelve triangles turns on by 2 radians a second about x, y
 * and z, is projected, and the triangles that face the viewer are texture-mapped far to near onto
 * a cleared screen. The palette runs from black up through red, yellow and white and back down
 * through cyan and blue to black.
 *
 * Port notes: plasmacube.cpp by Johan Gardhage (retro-demoeffects), on his RETRO library. The
 * phase moves on by 200 a second, taken in whole steps round 720. The product goes through an int
 * to its low byte, as the x86 build gave: C leaves a float too large for a byte undefined.
 */
class plasma_textured_cube final : public screen_effect {
public:
    plasma_textured_cube();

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
    std::array <std::uint8_t, texture_width * texture_height> m_texture{};
    obj_model m_model = obj_model::load(assets::cube_obj_data());
    float m_phase = 0;
    radian_angles m_angles;
};

plasma_textured_cube::plasma_textured_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    const auto set = [this, &r, &g, &b](int i) {
        screen().set_palette_color(i, dac_color(r, g, b));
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
    fill_sine_table(m_sin, {.period = 360});
}

void plasma_textured_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_phase = static_cast <float>(static_cast <double>(m_phase) + seconds * 200);
    // WRAP: the counter as an unsigned integer, round the plasma's frames
    const auto f = static_cast <std::size_t>(static_cast <unsigned>(m_phase) % plasma_frames);
    for (std::size_t y = 0; y < texture_height; ++y) {
        const float row_value = 75 + m_sin[y + f * 2] * 2 + m_sin[y * 2 + f / 2] + m_sin[y + f] * 2;
        for (std::size_t x = 0; x < texture_width; ++x) {
            const float column_value = 75 + m_sin[x * 2 + f / 2] + m_sin[x + f * 2] + m_sin[x / 2 + f] * 2;
            m_texture[y * texture_width + x] = static_cast <std::uint8_t>(static_cast <int>(row_value * column_value));
        }
    }
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_texture(screen().pixels(), m_texture);
}

} // namespace

std::unique_ptr <effect_base> make_plasma_textured_cube() {
    return std::make_unique <plasma_textured_cube>();
}

} // namespace demoscene
