#include "stars.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../runtime/pascal_program.hh"

#include <euler/coordinates/point3.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Stars streaming through a box of space that turns about all three axes, seen in
 *        perspective.
 *
 * 101 stars have random places from -125 to 124 on each axis. Each retrace, one star after
 * another is put out where it was last drawn, turned about x, y and z by angles that each step by
 * one a retrace, projected as (160, 100) + 250·(x, y) / (250 - z), drawn in a cyan of about
 * 30 + z/8, the nearer the brighter, and moved 2 on in z, back to -125 once past 125. The stars
 * move in the box's own axes, so they stream along its turning z.
 *
 * Port notes: ROT2 by Bas van Gaalen. The program's own sines: the cosine is the table 192 on,
 * modulo 255. A star's screen position is a word, so one off the left or the top wraps and is not
 * drawn; its colour is its depth shifted as an unsigned word, kept to a byte.
 */
class rotating_starfield final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 250·x / (250 - z), z ← z + 2 (to -125 past 125), (x, y, z) turned by φ++ about x, y and z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "ROT2: a starfield streaming at the viewer while the box it fills turns about all three axes.";
    }

private:
    static constexpr std::size_t star_count = 101;  // NofPoints is 100: the stars are 0 to 100
    static constexpr int speed = 2;
    static constexpr int distance = 250;

    retrace_task run() override;
};

retrace_task rotating_starfield::run() {
    set_mode_13h();
    randomize();
    std::array <euler::point3i, star_count> stars{};
    for (euler::point3i& p : stars) {
        p.x = random(250) - 125;
        p.y = random(250) - 125;
        p.z = random(250) - 125;
    }
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, dac_color(0, i, i));
    }
    // DoRotation: SinTab is round(128·sin), its cosine SinTab[(a + 192) mod 255]
    const trig_tables& tables = wrapped_cosine_tables();
    const neutrino::point centre = screen().centre();
    // where the stars were drawn: words, as the program's arrays are, 0 before the first
    std::array <std::uint16_t, star_count> drawn_x{};
    std::array <std::uint16_t, star_count> drawn_y{};
    byte_angles angles{};
    do {
        co_await wait_retrace();
        for (std::size_t i = 0; i < star_count; ++i) {
            screen().draw_point(drawn_x[i], drawn_y[i], 0);
            euler::point3i& p = stars[i];
            const euler::vec3i r = rotate_by_tables(p.vec(), angles, tables);
            // the centre less (x·distance) div (z - distance), the words keeping their low 16 bits
            const neutrino::point s = perspective_project(r, distance);
            drawn_x[i] = static_cast <std::uint16_t>(centre.x - s.x);
            drawn_y[i] = static_cast <std::uint16_t>(centre.y - s.y);
            const auto shade = static_cast <std::uint8_t>((static_cast <std::uint16_t>(r.z()) >> 3) + 30);
            screen().draw_point(drawn_x[i], drawn_y[i], shade);
            p.z += speed;
            if (p.z > 125) {
                p.z = -125;
            }
        }
        angles.advance(1, 1, 1);
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_rotating_starfield() {
    return std::make_unique <rotating_starfield>();
}

} // namespace demoscene
