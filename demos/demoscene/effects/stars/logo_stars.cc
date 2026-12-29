#include "stars.hh"
#include "../../geometry/u3d.hh"
#include "../../assets/bas_pictures.hh"
#include "../../runtime/bas_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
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
    static constexpr int logo_width = 101;
    static constexpr int logo_height = 21;

    struct point {
        int x = 0, y = 0, z = 0;
    };

    retrace_task run() override;
    void place(point& p);
};

// A new place off the axis: x and y from -100 to 99, neither of them 0.
void logo_stars::place(point& p) {
    do {
        p.x = random(200) - 100;
        p.y = random(200) - 100;
    } while (p.x == 0 || p.y == 0);
}

retrace_task logo_stars::run() {
    // init: the logo in the corner, then the stars
    const indexed_picture& logo = gfxfx2_logo();
    set_mode_13h();
    set_palette(dac_palette(logo.palette));
    draw_image(319 - logo_width, 199 - logo_height, logo.pixels, logo_width, logo_height);
    randomize();
    std::array <point, star_count> stars{};
    for (point& p : stars) {
        do {
            p.x = random(200) - 100;
            p.y = random(200) - 100;
            p.z = random(300) - 100;
        } while (p.x == 0 || p.y == 0);
    }
    // dostars
    std::array <int, star_count> drawn_x{};
    std::array <int, star_count> drawn_y{};
    const std::span <std::uint8_t> pixels = screen().pixels();
    const auto dark_at = [&](int x, int y) -> std::uint8_t* {
        if (x < 0 || x > 319 || y < 0 || y > 199) {
            return nullptr;
        }
        std::uint8_t& c = pixels[static_cast <std::size_t>(y * screen_width + x)];
        return c < 40 ? &c : nullptr;
    };
    do {
        co_await wait_retrace();
        for (std::size_t i = 0; i < star_count; ++i) {
            point& p = stars[i];
            if (std::uint8_t* c = dark_at(drawn_x[i], drawn_y[i])) {
                *c = 0;
            }
            if (p.z < 200 - speed) {
                p.z += speed;
            } else {
                p.z = -100;
                place(p);
            }
            const neutrino::point s = u3d_project({p.x, p.y, p.z}, u3d_eye_distance, {160, 100});
            drawn_x[i] = s.x;
            drawn_y[i] = s.y;
            if (std::uint8_t* c = dark_at(drawn_x[i], drawn_y[i])) {
                *c = static_cast <std::uint8_t>((p.z + 100) / 9);
            }
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_logo_stars() {
    return std::make_unique <logo_stars>();
}

} // namespace demoscene
