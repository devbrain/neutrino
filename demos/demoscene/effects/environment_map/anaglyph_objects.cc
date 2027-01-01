#include "environment_maps.hh"
#include "mapped_object_program.hh"
#include "../../geometry/fixed_point_object.hh"
#include "../../runtime/turbo_pascal_real.hh"
#include "../../screen/display.hh"

#include <neutrino/input/keys.hh>

#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

constexpr std::int32_t eye = 2 * 65535;     // XOffs3D: each view shifted 2 left or right

/**
 * @brief A red and blue anaglyph on interleaved columns: the object drawn twice, shifted 2 left
 *        in red on the even columns and 2 right in blue on the odd ones.
 *
 * It draws as TEX does (textured_objects), but each pass, after one turn, it projects and fills
 * the object twice: shifted 2 left before the projection, so the shift shrinks with depth as a
 * second eye's view does, on the even columns with the colours as they are; then, the depth
 * buffer cleared, shifted 2 right on the odd columns with 63 added to the colours. Entries 0 to
 * 63 are red, Round(c/1.5), and 64 to 127 blue, c - 64, so each view shows in one of the
 * glasses' colours, each at half the screen's columns.
 *
 * Port notes: 3D/TEX.PAS by Daniel Vollmer (1996). Entry 63, where the blue view's darkest shade
 * falls, is red; it sets a third ramp from 128, red and blue, which nothing draws with. The left
 * view in red is what the right eye sees, so through glasses with red over the left eye the
 * relief comes out reversed, the nearer parts looking the farther. Its Wobble answer turns on
 * TEX3's wobble; its Double answer is set again each pass by the draw itself, so changes
 * nothing. W changes its Wobble answer, starting it again with it as that answer would; the speed
 * it wrote at its end is left out.
 */
class anaglyph_objects final : public mapped_object_program {
public:
    anaglyph_objects();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "X = 160 + 128(x ∓ 2)/(z + 40): x − 2 in red on the even columns, x + 2 in blue (+63) on the odd ones";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3D/TEX: TEX's objects for red and blue glasses, each eye's view on every other column; W wobbles "
               "them, O takes the next object.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) override;

    bool m_wobble = false;          // twocol, asked as Wobble
};

anaglyph_objects::anaglyph_objects() {
    namespace tp = turbo_pascal;
    const auto red = [](int c) { return static_cast <int>(std::lround(tp::software_ratio(c, 1.5))); };
    for (int c = 0; c <= 50; ++c) {
        screen().set_palette_color(c, dac_color(red(c), 0, 0));
    }
    for (int c = 0; c <= 13; ++c) {
        screen().set_palette_color(c + 51, dac_color(red(c + 51), 0, 0));
    }
    for (int c = 0; c <= 50; ++c) {
        screen().set_palette_color(c + 64, dac_color(0, 0, c));
    }
    for (int c = 0; c <= 13; ++c) {
        screen().set_palette_color(c + 64 + 51, dac_color(0, 0, c + 51));
    }
    for (int c = 0; c <= 50; ++c) {
        screen().set_palette_color(c + 128, dac_color(red(c), 0, c));
    }
    for (int c = 0; c <= 13; ++c) {
        screen().set_palette_color(c + 128 + 51, dac_color(red(c + 51), 0, c + 51));
    }
}

void anaglyph_objects::keys(const neutrino::input_snapshot& in) {
    mapped_object_program::keys(in);
    if (in.pressed(neutrino::key::w)) {
        m_wobble = !m_wobble;
        restart();
    }
}

void anaglyph_objects::pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) {
    rotate_fixed_point_object(object(), turn(angle));
    if (m_wobble) {
        wobble_fixed_point_object(object(), number);
    }
    project_fixed_point_object(object(), {.x_3d = -eye});
    draw(page, {.color_add = 0, .columns = span_columns::even});
    clear_depth();
    project_fixed_point_object(object(), {.x_3d = eye});
    draw(page, {.color_add = 63, .columns = span_columns::odd});
}

} // namespace

std::unique_ptr <effect_base> make_anaglyph_objects() {
    return std::make_unique <anaglyph_objects>();
}

} // namespace demoscene
