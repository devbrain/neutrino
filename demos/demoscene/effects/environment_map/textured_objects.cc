#include "environment_maps.hh"
#include "vollmer_program.hh"
#include "../../geometry/vollmer_object.hh"
#include "../../screen/display.hh"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief TEX by Daniel Vollmer (1996): an object turning, environment- and texture-mapped over a
 *        depth buffer.
 *
 * Each pass, in mode 13h on a buffer copied to the screen, the program clears the buffer, and the
 * depth buffer to 127, takes its angle a a 512th of a turn on and turns the object by a about x,
 * 2a about y and −a about z, from tables of 65535 times each 512th's sine and cosine, worked out
 * in Turbo Pascal's software Reals and rounded. Its engine turns each point, its normal and each
 * face's normal in 16.16 fixed point, each product bits 16 to 47 of the 64-bit one; a point shows
 * at (160, 100) plus 128 times its x and y over its z + 40, rounded toward 0, its depth z/64. Each
 * face whose turned normal's z is under a fifth is filled a row at a time over the depth buffer:
 * its edges set each row's span with its depth, its place in the texture along fixed corners of
 * it, and its place in the environment, (n + 1) · 16384 for each corner's turned normal n; a pixel
 * nearer than the buffer holds takes the shade of the texel's value and the environment's from a
 * table of Reals, then its depth (vollmer_spans). The texture is TEXTURE.002's first 32 rows, each
 * texel 2 pixels wide and 4 high, the environment the left half of 128X256.RAW. The points'
 * normals are their faces' averaged; a face's normal is the cross product of its first corners.
 *
 * Its two questions after the object, whether to show it twice and in two colours, change
 * nothing in it. Its start and its object key are vollmer_program's.
 *
 * The program ran as fast as it could; here a pass takes a retrace. The program ran until Esc;
 * here it runs until the card is left, and how fast it ran, which it wrote at the end, is left
 * out.
 */
class textured_objects final : public vollmer_program {
public:
    textured_objects();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "X = 160 + 128x/(z + 40), Y = 100 + 128y/(z + 40); environment at (n + 1)·16384; colour = "
               "shade[texel][environment], nearest first by the depth buffer";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "TEX: an object turning, its faces texture-mapped and lit from an environment map, over a depth "
               "buffer; O takes the next object.";
    }

private:
    void pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) override;
};

textured_objects::textured_objects() {
    for (int c = 0; c <= 100; ++c) {
        screen().set_palette_color(c, dac_color(c / 10, c / 15, c / 3));
        screen().set_palette_color(c + 128, dac_color(c / 3, c / 15, c / 3));
    }
    for (int c = 0; c <= 26; ++c) {
        screen().set_palette_color(c + 101, dac_color(7 + c * 2, 10 + c * 2, 33 + c));
        screen().set_palette_color(c + 229, dac_color(33 + c, 7 + c * 2, 33 + c));
    }
}

void textured_objects::pass(std::span <std::uint8_t> page, int angle, std::uint32_t) {
    rotate_vollmer_object(object(), turn(angle));
    project_vollmer_object(object(), {});
    draw(page, {});
}

} // namespace

std::unique_ptr <effect_base> make_textured_objects() {
    return std::make_unique <textured_objects>();
}

} // namespace demoscene
