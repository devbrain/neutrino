#include "glenzes.hh"
#include "glenz3_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A glenz solid: every face drawn, each adding its colour index to the pixels under it, so
 *        where faces cover each other the index climbs into reds and whites.
 *
 * The model is a cube with a pyramid on each face, 24 triangles, each of colour 1 or 2. The
 * palette makes the sums show: 1 is black, 2 dark red, 3 light red, 4 and 5 white. Each frame the
 * screen is cleared, the model turns on by 2 radians a second about x, y and z, is projected, and
 * all its faces are added, so a pixel comes to the sum of the faces over it.
 *
 * Port notes: glenzcube.cpp by Johan Gardhage (retro-demoeffects); its faces are added far to
 * near, as its library draws them, though the sum does not depend on the order.
 */
class glenz_cube final : public screen_effect {
public:
    glenz_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel += c(face), c = 1 or 2: the sum of the faces over each pixel";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "glenzcube.cpp: a cube with a pyramid on each face, its translucent faces adding up to reds "
               "and whites.";
    }

private:
    void frame() override;

    obj_model m_model = obj_model::load(assets::glenz3_obj_data());
    radian_angles m_angles;
};

glenz_cube::glenz_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    screen().set_palette_color(0, neutrino::color(0, 0, 0));
    screen().set_palette_color(1, neutrino::color(0, 0, 0));
    screen().set_palette_color(2, dac_color(40, 15, 15));      // dark red
    screen().set_palette_color(3, dac_color(60, 24, 24));      // light red
    screen().set_palette_color(4, dac_color(60, 60, 60));      // light white
    screen().set_palette_color(5, dac_color(63, 63, 63));      // dark white
    constexpr std::array <int, 24> c = {1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 1, 1, 2, 2};
    for (std::size_t i = 0; i < m_model.faces().size() && i < c.size(); ++i) {
        m_model.set_face_color(i, c[i]);
    }
}

void glenz_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(1, screen().centre());
    m_model.render_glenz(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_glenz_cube() {
    return std::make_unique <glenz_cube>();
}

} // namespace demoscene
