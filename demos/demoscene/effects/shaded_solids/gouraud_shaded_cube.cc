#include "solids.hh"
#include "cube_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Gouraud shading: a turning cube lit at its corners, the corners' colours blended across
 *        each face.
 *
 * The cube is twelve triangles with a normal at each corner pointing out from the middle. Each
 * frame, on a cleared screen, it turns on by 2 radians a second about x, y and z and is projected,
 * and the faces facing the viewer are filled far to near. Each corner's colour is 52 plus 32 times
 * the cosine between its normal and the light, which comes from the viewer, held to 52 to 83, and
 * the colours are blended along the edges and across each row: the palette there runs from dark
 * reds to pink, so the corners nearest the viewer glow.
 *
 * Port notes: gouraudcube.cpp by Johan Gardhage (retro-demoeffects).
 */
class gouraud_shaded_cube final : public screen_effect {
public:
    gouraud_shaded_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "corner colour = 52 + 32·cos(corner normal, light), blended across the face";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "gouraudcube.cpp: a cube turning, its faces shaded smoothly from corner to corner by the light "
               "from the viewer.";
    }

private:
    void frame() override;

    obj_model m_model = obj_model::load(assets::cube_obj_data());
    radian_angles m_angles;
};

gouraud_shaded_cube::gouraud_shaded_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    // 64 dark reds, then 32 redder and whiter; the bytes wrap as the program's do
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, neutrino::color(r, 0, 0));
        ++r;
    }
    for (int i = 64; i < 96; ++i) {
        screen().set_palette_color(i, neutrino::color(r, g, b));
        ++r;
        g = static_cast <std::uint8_t>(g + 11);
        b = static_cast <std::uint8_t>(b + 11);
    }
    m_model.base_color = 52;
    m_model.shade_count = 32;
    m_model.set_light_source(0, 0, -1);
}

void gouraud_shaded_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_gouraud(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_gouraud_shaded_cube() {
    return std::make_unique <gouraud_shaded_cube>();
}

} // namespace demoscene
