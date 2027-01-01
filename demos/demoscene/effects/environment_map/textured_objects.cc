#include "environment_maps.hh"
#include "mapped_object_program.hh"
#include "../../geometry/fixed_point_object.hh"
#include "../../screen/display.hh"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Environment and texture mapping over a depth buffer: each pixel of a face shaded by a
 *        texel and by the spot of an environment map its normal points at.
 *
 * Each pass a goes a 512th of a turn further and the object is turned by a about x, 2a about y and
 * -a about z, its points' normals with it; each point shows at (160, 100) + 128·(x, y)/(z + 40),
 * its depth z/64. A face whose turned normal's z is under a fifth faces the viewer and is filled a
 * row at a time: its edges give each row's span its depth, its place in the texture along the
 * face's fixed texture corners, and its place in the environment, (n + 1)·16384 of each corner's
 * turned normal n, so the normals' x and y pick where on the map the light falls. A pixel nearer
 * than the depth buffer holds takes shade[texel][environment] from a table, and its depth. A
 * point's normal is the mean of its faces', so the reflection runs smoothly over the edges. The
 * texture is TEXTURE.002's first 32 rows, a texel 2 pixels wide and 4 high; the environment is the
 * left half of 128X256.RAW; the colours are a blue ramp.
 *
 * Port notes: TEX.PAS by Daniel Vollmer (1996). It turns in 16.16 fixed point, each product bits
 * 16 to 47 of the 64-bit one, from tables of 65535 times each 512th's sine and cosine worked out
 * in Turbo Pascal's software Reals and rounded; a point's place is rounded toward 0; a face's
 * normal is the cross product of its first corners. Its two questions after the object, whether
 * to show it twice and in two colours, change nothing in it; the speed it wrote at its end is
 * left out.
 */
class textured_objects final : public mapped_object_program {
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
    rotate_fixed_point_object(object(), turn(angle));
    project_fixed_point_object(object(), {});
    draw(page, {});
}

} // namespace

std::unique_ptr <effect_base> make_textured_objects() {
    return std::make_unique <textured_objects>();
}

} // namespace demoscene
