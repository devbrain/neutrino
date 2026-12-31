#include "environment_maps.hh"
#include "vollmer_program.hh"
#include "../../geometry/vollmer_object.hh"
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
 * @brief TEX's 3D version by Daniel Vollmer (1996), 3D/TEX: the object for red and blue glasses,
 *        its view shifted left in red on the even columns and shifted right in blue on the odd
 *        ones.
 *
 * It is TEX's program (textured_objects) but for its palette and its draw: each pass it turns the
 * object once, then shows and fills it twice, shifted 2 left (x_3d −2) on the even columns, the
 * colours as they are, then, the depth buffer cleared, shifted 2 right on the odd columns, 63
 * added to the colours (vollmer_spans' even and odd columns). Its palette makes entries 0 to 63
 * red, Round(c/1.5), and 64 to 127 blue, c − 64, so entry 63, where the blue view's darkest
 * shade falls, is red; it sets a third ramp from 128, red and blue, which nothing draws with. Its
 * Wobble answer turns on TEX3's wobble (wobble_vollmer_object()); its Double answer is set again
 * each pass by the draw itself, so changes nothing.
 *
 * Through glasses with red over the left eye its relief comes out reversed, its nearer parts
 * looking the farther.
 *
 * Its start and its object key are vollmer_program's; W changes its Wobble answer, starting it
 * again with it as that answer would.
 *
 * The program ran as fast as it could; here a pass takes a retrace. The program ran until Esc;
 * here it runs until the card is left, and how fast it ran, which it wrote at the end, is left
 * out.
 */
class anaglyph_objects final : public vollmer_program {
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
    vollmer_program::keys(in);
    if (in.pressed(neutrino::key::w)) {
        m_wobble = !m_wobble;
        restart();
    }
}

void anaglyph_objects::pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) {
    rotate_vollmer_object(object(), turn(angle));
    if (m_wobble) {
        wobble_vollmer_object(object(), number);
    }
    project_vollmer_object(object(), {.x_3d = -eye});
    draw(page, {.color_add = 0, .columns = vollmer_columns::even});
    clear_depth();
    project_vollmer_object(object(), {.x_3d = eye});
    draw(page, {.color_add = 63, .columns = vollmer_columns::odd});
}

} // namespace

std::unique_ptr <effect_base> make_anaglyph_objects() {
    return std::make_unique <anaglyph_objects>();
}

} // namespace demoscene
