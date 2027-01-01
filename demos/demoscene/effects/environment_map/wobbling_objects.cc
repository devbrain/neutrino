#include "environment_maps.hh"
#include "mapped_object_program.hh"
#include "../../geometry/fixed_point_object.hh"
#include "../../screen/display.hh"

#include <neutrino/input/keys.hh>

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Environment mapping on a wobbling object: after each turn every point is moved and its
 *        normal bent by sines of the pass and of the point's number, so the surface ripples and
 *        its reflection swims.
 *
 * It draws as TEX does (textured_objects). After the turn, point k on pass t gains
 * (sin(64t + 128k), cos(32t + 64k), 2 sin(64t + 128k)), the angles in 512ths of a turn, and its
 * normal's x gains u = sin(8t + 128k)/4 and its y loses it, each held to ±1; the points' moves
 * bend the faces, the normals' bend the environment across them. Double draws the object a
 * second time each pass, turned by -2a about x, a about y and 2a about z, into the same buffers,
 * so the depth buffer cuts the two through each other. Two Colours adds 128 to the colours of the
 * first, third, fifth ... faces, which then take the violet ramp instead of the blue.
 *
 * Port notes: TEX3.PAS by Daniel Vollmer (1996). D and T change its Double and Two Colours
 * answers, starting it again with them as those answers would; the speed it wrote at its end is
 * left out.
 */
class wobbling_objects final : public mapped_object_program {
public:
    wobbling_objects();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "p += (sin(64t + 128k), cos(32t + 64k), 2 sin(64t + 128k)) for point k on pass t, in 512ths; "
               "(n_x, n_y) += (u, −u), u = sin(8t + 128k)/4, held to ±1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "TEX3: TEX's objects wobbling, their points and normals moved by sines each pass; D draws a second, "
               "T colours every other face, O takes the next object.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) override;
    void draw_turned(std::span <std::uint8_t> page, const fixed_matrix& by, std::uint32_t number);

    bool m_double = false;          // Dub
    bool m_two_colors = false;      // twocol
};

wobbling_objects::wobbling_objects() {
    for (int c = 0; c <= 100; ++c) {
        screen().set_palette_color(c, dac_color(c / 9, c / 13, c / 2));
    }
    for (int c = 0; c <= 26; ++c) {
        screen().set_palette_color(c + 101, dac_color(10 + c * 2, 8 + c * 2, (c + 101) / 2));
    }
    for (int c = 0; c <= 100; ++c) {
        screen().set_palette_color(c + 128, dac_color(c / 2, c / 13, c / 2));
    }
    for (int c = 0; c <= 26; ++c) {
        screen().set_palette_color(c + 101 + 128, dac_color((c + 101) / 2, 8 + c * 2, (c + 101) / 2));
    }
}

void wobbling_objects::keys(const neutrino::input_snapshot& in) {
    mapped_object_program::keys(in);
    if (in.pressed(neutrino::key::d)) {
        m_double = !m_double;
        restart();
    }
    if (in.pressed(neutrino::key::t)) {
        m_two_colors = !m_two_colors;
        restart();
    }
}

void wobbling_objects::draw_turned(std::span <std::uint8_t> page, const fixed_matrix& by, std::uint32_t number) {
    rotate_fixed_point_object(object(), by);
    wobble_fixed_point_object(object(), number);
    project_fixed_point_object(object(), {});
    draw(page, {.two_colors = m_two_colors});
}

void wobbling_objects::pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) {
    draw_turned(page, turn(angle), number);
    if (m_double) {
        // SetMatrix(-(AngleX + AngleX) and 511, AngleX, (AngleX + AngleX) and 511)
        const int twice = angle + angle;
        draw_turned(page, turn_by_512ths(-twice & (angles - 1), angle, twice & (angles - 1)), number);
    }
}

} // namespace

std::unique_ptr <effect_base> make_wobbling_objects() {
    return std::make_unique <wobbling_objects>();
}

} // namespace demoscene
