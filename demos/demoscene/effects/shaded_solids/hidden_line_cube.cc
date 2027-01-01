#include "solids.hh"
#include "cube4_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Hidden lines: a wireframe cube turning, only the edges of the faces towards the viewer
 *        drawn.
 *
 * Each frame, on a cleared screen, the cube turns on by 2 radians a second about x, y and z and is
 * projected. A face looks at the viewer where its corners go round anticlockwise on the screen;
 * those faces are sorted far to near and their edges drawn in colour 1.
 *
 * Port notes: hiddenlinecube.cpp by Johan Gardhage (retro-demoeffects). The program picks colour
 * 1 at random at its start; here the random numbers start from the same seed every run.
 */
class hidden_line_cube final : public screen_effect {
public:
    hidden_line_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "face drawn where (x1 - x0)·(y0 - y2) - (y1 - y0)·(x0 - x2) > 0";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "hiddenlinecube.cpp: a wireframe cube turning, the edges of the faces turned away left out, in "
               "a colour picked at random.";
    }

private:
    void frame() override;

    glibc_random m_random;
    obj_model m_model = obj_model::load(assets::cube4_obj_data());
    radian_angles m_angles;
};

hidden_line_cube::hidden_line_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    // RETRO_SetColor(1, RANDOM(256), RANDOM(256), RANDOM(256)): the program's compiler works its
    // arguments out last first, and a 256 is 0 as a byte
    const auto b = static_cast <std::uint8_t>(random_scaled(m_random, 256));
    const auto g = static_cast <std::uint8_t>(random_scaled(m_random, 256));
    const auto r = static_cast <std::uint8_t>(random_scaled(m_random, 256));
    screen().set_palette_color(1, neutrino::color(r, g, b));
    m_model.base_color = 1;
}

void hidden_line_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_hidden_lines(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_hidden_line_cube() {
    return std::make_unique <hidden_line_cube>();
}

} // namespace demoscene
