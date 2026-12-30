#include "stars.hh"
#include "../../geometry/u3d.hh"
#include "../../pictures/bas_pictures.hh"
#include "../../runtime/bas_program.hh"

#include <euler/coordinates/point3.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief 3D_STARS by Bas van Gaalen: 300 stars flying at the viewer through u_3d's perspective,
 *        2 a retrace, in a grey as bright as they are near, around the GFXFX2 logo in the screen's
 *        bottom right corner.
 *
 * A star that passes the viewer goes back to the far end at a new place off the axis. A star is
 * drawn and put out only on the dark colours below 40, so the logo's bright colours stay whole
 * while its dark greys, below 40 too, are drawn over and put out to black; a star is put out
 * before it moves. The program ran until a key; one that ends starts again.
 */
class logo_stars final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x', y') = (160, 100) + 200·(x, y) / (z - 200), z ← z + 2 (to -100 past 198), c = (z + 100) / 9";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3D_STARS: 300 stars flying at the viewer around the GFXFX2 logo in the corner.";
    }

private:
    static constexpr int speed = 2;
    static constexpr std::size_t star_count = 300;

    retrace_task run() override;
    void place(euler::point3i& p);
};

// A new place off the axis: x and y from -100 to 99, neither of them 0.
void logo_stars::place(euler::point3i& p) {
    do {
        p.x = random(200) - 100;
        p.y = random(200) - 100;
    } while (p.x == 0 || p.y == 0);
}

retrace_task logo_stars::run() {
    // init: the logo in the corner, then the stars
    const picture& logo = gfxfx2_logo();
    set_mode_13h();
    set_palette(dac_palette(logo.palette));
    draw_image(screen_width - 1 - logo.width, screen_height - 1 - logo.height, logo);
    randomize();
    std::array <euler::point3i, star_count> stars{};
    for (euler::point3i& p : stars) {
        do {
            p.x = random(200) - 100;
            p.y = random(200) - 100;
            p.z = random(300) - 100;
        } while (p.x == 0 || p.y == 0);
    }
    // dostars
    std::array <neutrino::point, star_count> drawn{};
    // the stars go behind the logo: only a pixel below colour 40 takes one
    const auto draw_dark = [this](neutrino::point at, std::uint8_t c) {
        if (screen().get_index(at) < 40) {
            screen().draw_point(at, c);
        }
    };
    const neutrino::point centre = screen().centre();
    do {
        co_await wait_retrace();
        for (std::size_t i = 0; i < star_count; ++i) {
            euler::point3i& p = stars[i];
            draw_dark(drawn[i], 0);
            if (p.z < 200 - speed) {
                p.z += speed;
            } else {
                p.z = -100;
                place(p);
            }
            drawn[i] = u3d_project(p.vec(), u3d_eye_distance, centre);
            draw_dark(drawn[i], static_cast <std::uint8_t>((p.z + 100) / 9));
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_logo_stars() {
    return std::make_unique <logo_stars>();
}

} // namespace demoscene
