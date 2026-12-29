#include "picture_scale.hh"
#include "../../bas_pictures.hh"
#include "../../bas_program.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <span>

namespace demoscene {

namespace {

// SCALE.PAS's ptab: the picture's bounce, 25 rows above its lowest
constexpr std::array <std::uint8_t, 256> bounce{
    123, 121, 119, 117, 115, 114, 112, 110, 108, 106, 104, 103, 101, 99, 97, 96, 94, 92, 91, 89,
    87, 86, 84, 82, 81, 79, 78, 76, 75, 73, 72, 70, 69, 67, 66, 64, 63, 62, 60, 59,
    58, 56, 55, 54, 52, 51, 50, 49, 48, 46, 45, 44, 43, 42, 41, 39, 38, 37, 36, 35,
    34, 33, 32, 31, 30, 29, 28, 27, 26, 26, 25, 24, 23, 22, 21, 21, 20, 19, 18, 17,
    17, 16, 15, 15, 14, 13, 13, 12, 12, 11, 10, 10, 9, 9, 8, 8, 7, 7, 6, 6,
    5, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 7, 7, 7, 8,
    8, 9, 9, 10, 11, 11, 12, 12, 13, 14, 14, 15, 16, 16, 17, 18, 19, 19, 20, 21,
    22, 23, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 46, 47, 48, 49, 51, 52, 53, 54, 56, 57, 58, 60, 61, 62, 64, 65,
    67, 68, 69, 71, 72, 74, 75, 77, 78, 80, 82, 83, 85, 86, 88, 90, 91, 93, 95, 96,
    98, 100, 102, 103, 105, 107, 109, 111, 113, 114, 116, 118, 120, 122, 124, 126};

/**
 * @brief SCALE by Bas van Gaalen: BOTS.PCX through his unit's scalepic, which draws a picture
 *        into any rectangle, mirrored where its corners are given the other way round.
 *
 * Five parts, each to a key (Enter) or a wait: the picture bounces as a 101-pixel square,
 * squashed against the walls and the floor; two copies turn about the vertical and the
 * horizontal axis, a cosine of the turn their size; it zooms in from the corner to 599x201,
 * clipped right and below; it is mirrored to four quarters; and it is scaled and
 * mirrored into random rectangles, one a retrace. The loops that waited for no retrace draw one
 * pass a retrace here.
 */
class scale_program final : public bas_program {
public:
    scale_program();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "src(x, y) = (round(i·w / Δx), round(j·h / Δy)), Δx = |x₂ - x₁| + 1, mirrored for x₂ < x₁";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCALE: BOTS.PCX bounced and squashed, turned about both axes, zoomed, mirrored and "
               "scattered.";
    }

private:
    retrace_task run() override;

    pal_type m_picture{};
    std::array <std::uint8_t, screen_pixel_count> m_virscr{};
};

scale_program::scale_program() {
    const indexed_picture& bots = bots_picture();
    for (std::size_t i = 0; i < m_picture.size(); ++i) {
        const neutrino::color& c = bots.palette[i];
        m_picture[i] = {static_cast <std::uint8_t>(c.r >> 2), static_cast <std::uint8_t>(c.g >> 2),
                        static_cast <std::uint8_t>(c.b >> 2)};
    }
}

retrace_task scale_program::run() {
    const std::span <const std::uint8_t> pic = bots_picture().pixels;
    const std::span <std::uint8_t> vidptr = screen().pixels();
    setvideo();
    setpal(m_picture);
    cls(m_virscr);

    // bump'n'scale picture, on the virtual screen
    int dir = 3;
    std::uint8_t pidx = 128;
    int px = 0;
    int py = 0;
    int px2 = 0;
    int py2 = 0;
    int vx = 10;
    do {
        vga_fill(m_virscr, px, py, px2, py2, 0);
        if (vx < -50 || vx > 260) {
            dir = -dir;
        }
        const int vy = 25 + bounce[pidx];
        const int vy2 = vy + 100;
        pidx = static_cast <std::uint8_t>(pidx + 4);
        if (vy2 < 200) {
            vx += dir;
        }
        const int vx2 = vx + 100;
        const int x = std::max(vx, 0);
        const int x2 = std::min(vx2, 319);
        const int y = vy;
        const int y2 = std::min(vy2, 199);
        px = x;
        px2 = x2;
        py = y;
        py2 = y2;
        co_await vretrace();
        scalepic(pic, 320, 200, x, y, x2, y2, m_virscr);
        flip(m_virscr, vidptr);
    } while (!keypressed());
    clearkeybuf();

    // rotate pictures, vertical and horizontal
    cls(m_virscr);
    cls(vidptr);
    std::array <int, 256> stab{};
    for (std::size_t j = 0; j < stab.size(); ++j) {
        stab[j] = static_cast <int>(std::lround(std::cos(2 * std::numbers::pi * static_cast <double>(j) / 255) * 50));
    }
    std::uint8_t j = 255;                       // where the table's loop left it
    std::uint8_t k = 128;
    constexpr std::size_t band = 50 * screen_width;
    do {
        vga_fill(m_virscr, 40, 50, 280, 150, 0);
        scalepic(pic, 320, 200, 40, 100 - stab[j], 140, 100 + stab[j], m_virscr);
        scalepic(pic, 320, 200, 230 - stab[k], 50, 230 + stab[k], 150, m_virscr);
        flip(std::span <const std::uint8_t>(m_virscr).subspan(band), vidptr.subspan(band));
        j = static_cast <std::uint8_t>(j + 3);
        k = static_cast <std::uint8_t>(k + 4);
        co_await vretrace();
    } while (!keypressed());
    clearkeybuf();

    // zoom in, with right and bottom clipping, on the screen
    cls(vidptr);
    int i = 1;
    int row = 1;
    do {
        scalepic(pic, 320, 200, 0, 0, i, row, vidptr);
        i += 3;
        ++row;
        co_await vretrace();
    } while (!keypressed() && row <= 200);
    co_await waitkey(5);

    // mirror to four directions
    cls(vidptr);
    scalepic(pic, 320, 200, 0, 0, 150, 90, vidptr);
    scalepic(pic, 320, 200, 310, 0, 160, 90, vidptr);
    scalepic(pic, 320, 200, 0, 190, 150, 100, vidptr);
    scalepic(pic, 320, 200, 310, 190, 160, 100, vidptr);
    co_await waitkey(5);

    // randomly scale'n'mirror
    cls(vidptr);
    randomize();
    do {
        const int x1 = random(320);
        const int y1 = random(200);
        const int x2 = random(320);
        const int y2 = random(200);
        scalepic(pic, 320, 200, x1, y1, x2, y2, vidptr);
        co_await vretrace();
    } while (!keypressed());
    co_await waitkey(1);
}

} // namespace

std::unique_ptr <effect_base> make_scale() {
    return std::make_unique <scale_program>();
}

} // namespace demoscene
