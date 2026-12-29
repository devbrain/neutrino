#include "stars.hh"
#include "../../bas_3d.hh"
#include "../../bas_pictures.hh"
#include "../../bas_program.hh"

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
    static constexpr int max_stars = 300;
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
    setvideo();
    pal_type pal{};
    for (std::size_t i = 0; i < pal.size(); ++i) {
        const neutrino::color c = logo.palette[i];
        pal[i] = {static_cast <std::uint8_t>(c.r >> 2), static_cast <std::uint8_t>(c.g >> 2),
                  static_cast <std::uint8_t>(c.b >> 2)};
    }
    setpal(pal);
    displaypic(319 - logo_width, 199 - logo_height, logo.pixels, logo_width, logo_height);
    randomize();
    std::array <point, max_stars> points{};
    for (point& p : points) {
        do {
            p.x = random(200) - 100;
            p.y = random(200) - 100;
            p.z = random(300) - 100;
        } while (p.x == 0 || p.y == 0);
    }
    // dostars
    std::array <int, max_stars> xp{};
    std::array <int, max_stars> yp{};
    const std::span <std::uint8_t> pixels = screen().pixels();
    const auto dark_at = [&](int x, int y) -> std::uint8_t* {
        if (x < 0 || x > 319 || y < 0 || y > 199) {
            return nullptr;
        }
        std::uint8_t& c = pixels[static_cast <std::size_t>(y * screen_width + x)];
        return c < 40 ? &c : nullptr;
    };
    do {
        co_await vretrace();
        for (std::size_t i = 0; i < points.size(); ++i) {
            point& p = points[i];
            if (std::uint8_t* c = dark_at(xp[i], yp[i])) {
                *c = 0;
            }
            if (p.z < 200 - speed) {
                p.z += speed;
            } else {
                p.z = -100;
                place(p);
            }
            bas_3d::conv3dto2d(xp[i], yp[i], p.x, p.y, p.z);
            xp[i] += 160;
            yp[i] += 100;
            if (std::uint8_t* c = dark_at(xp[i], yp[i])) {
                *c = static_cast <std::uint8_t>((p.z + 100) / 9);
            }
        }
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_logo_stars() {
    return std::make_unique <logo_stars>();
}

} // namespace demoscene
