#include "glenzes.hh"
#include "cube4_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../screen/screen_effect.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A lit glenz cube: every face drawn, each adding its shade to the pixels under it, a face
 *        turned away from the screen at half the light.
 *
 * Each frame the screen is cleared, the cube turns on by 2 radians a second about x, y and z and
 * is projected, and all six faces are added. A face's shade is 30 + 64·cos θ, θ between its
 * normal and the light, which shines from the viewer; a face turned away from the screen takes
 * half the cosine, and the shade is held to 0 to 93. Where a front face covers a back one the two
 * shades add up, into the palette's 120 purples from entry 8.
 *
 * Port notes: glenzshadedcube.cpp by Johan Gardhage (retro-demoeffects). Its purples' red is 15
 * below their blue, so the first seven reds fall below 0; they are the low bytes of the negative
 * integers, as the program's x86 build gave them.
 */
class shaded_glenz_cube final : public screen_effect {
public:
    shaded_glenz_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel += 30 + 64·cos(face normal, light), half the cosine for a face turned away";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "glenzshadedcube.cpp: a cube of translucent purple faces lit from the viewer, its back faces at "
               "half the light.";
    }

private:
    void frame() override;

    obj_model m_model = obj_model::load(assets::cube4_obj_data());
    radian_angles m_angles;
};

shaded_glenz_cube::shaded_glenz_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    // Entries 8 to 127: purples, their red 15 below their blue
    const float p = 0.8f;
    const float d = 10;
    float r = d;
    for (int i = 8; i < 128; ++i) {
        const auto red = static_cast <std::uint8_t>(static_cast <int>(r - 15));
        screen().set_palette_color(i, neutrino::color(red, 0, static_cast <std::uint8_t>(r)));
        r += p;
    }
    for (std::size_t i = 0; i < m_model.faces().size(); ++i) {
        m_model.set_face_color(i, 30);
    }
    m_model.base_color = 0;
    m_model.shade_count = 64;
    m_model.set_light_source(0, 0, -1);
}

void shaded_glenz_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_glenz_shaded(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_shaded_glenz_cube() {
    return std::make_unique <shaded_glenz_cube>();
}

} // namespace demoscene
