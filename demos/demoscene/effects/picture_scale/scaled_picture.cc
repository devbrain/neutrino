#include "picture_scale.hh"
#include "../../geometry/sine_table.hh"
#include "../../pictures/gfx_fx2_pictures.hh"
#include "../../runtime/pascal_program.hh"

#include <euler/math/basic.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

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
 * @brief Scaling by nearest pixels: a picture drawn into any rectangle, and mirrored where the
 *        rectangle's corners are given the other way round.
 *
 * For a rectangle Δx = |x₂ - x₁| + 1 columns wide and Δy rows high, its column i shows the
 * picture's column round(i·w / Δx) and its row j the picture's row round(j·h / Δy), w and h the
 * picture's size; with x₂ left of x₁ the columns are walked from the right, a mirror, and so for
 * the rows. Five parts show it on BOTS.PCX: the picture bounces as a 101-pixel square, squashed
 * where the walls and the floor cut its rectangle; two copies turn, one about each axis, as
 * their height or width is a cosine that goes negative, which mirrors them; it grows from the
 * corner to 599x201, clipped right and below; it is mirrored into four quarters; and it is drawn
 * into random rectangles, one a retrace.
 *
 * Port notes: SCALE by Bas van Gaalen, on his unit's scalepic. Each part lasts until a key
 * (Enter) or a wait.
 */
class scaled_picture final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "src(x, y) = (round(i·w / Δx), round(j·h / Δy)), Δx = |x₂ - x₁| + 1, mirrored for x₂ < x₁";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCALE: BOTS.PCX bounced and squashed, turned about both axes, zoomed, mirrored and "
               "scattered.";
    }

private:
    retrace_task run() override;

    palette m_picture = to_dac_colors(bots_picture().palette);
    std::array <std::uint8_t, screen_pixel_count> m_page{};
};

retrace_task scaled_picture::run() {
    const picture& bots = bots_picture();
    const std::span <std::uint8_t> video = screen().pixels();
    set_mode_13h();
    set_palette(m_picture);
    clear(m_page);

    // bump'n'scale picture, on the virtual screen
    int dir = 3;
    std::uint8_t bounce_at = 128;
    int last_x1 = 0;
    int last_y1 = 0;
    int last_x2 = 0;
    int last_y2 = 0;
    int left = 10;
    do {
        draw_rect_fill(m_page, last_x1, last_y1, last_x2, last_y2, 0);
        if (left < -50 || left > 260) {
            dir = -dir;
        }
        const int top = 25 + bounce[bounce_at];
        const int bottom = top + 100;
        bounce_at = static_cast <std::uint8_t>(bounce_at + 4);
        if (bottom < screen_height) {
            left += dir;
        }
        const int right = left + 100;
        const int x1 = euler::max(left, 0);
        const int x2 = euler::min(right, screen_width - 1);
        const int y1 = top;
        const int y2 = euler::min(bottom, screen_height - 1);
        last_x1 = x1;
        last_x2 = x2;
        last_y1 = y1;
        last_y2 = y2;
        co_await wait_retrace();
        draw_image_scaled(bots, x1, y1, x2, y2, m_page);
        flip(m_page, video);
    } while (!key_pressed());
    clear_keys();

    // rotate pictures, vertical and horizontal
    clear(m_page);
    clear(video);
    std::array <int, 256> cosine{};
    fill_sine_table(cosine, {.amplitude = 50, .period = 255, .shape = wave::cosine});
    std::uint8_t vertical = 255;                // the table loop's variable, where the loop left it
    std::uint8_t horizontal = 128;
    constexpr std::size_t band = 50 * screen_width;
    do {
        draw_rect_fill(m_page, 40, 50, 280, 150, 0);
        draw_image_scaled(bots, 40, 100 - cosine[vertical], 140, 100 + cosine[vertical], m_page);
        draw_image_scaled(bots, 230 - cosine[horizontal], 50, 230 + cosine[horizontal], 150, m_page);
        flip(std::span <const std::uint8_t>(m_page).subspan(band), video.subspan(band));
        vertical = static_cast <std::uint8_t>(vertical + 3);
        horizontal = static_cast <std::uint8_t>(horizontal + 4);
        co_await wait_retrace();
    } while (!key_pressed());
    clear_keys();

    // zoom in, with right and bottom clipping, on the screen
    clear(video);
    int right = 1;
    int bottom = 1;
    do {
        draw_image_scaled(bots, 0, 0, right, bottom, video);
        right += 3;
        ++bottom;
        co_await wait_retrace();
    } while (!key_pressed() && bottom <= screen_height);
    co_await wait_key(5);

    // mirror to four directions
    clear(video);
    draw_image_scaled(bots, 0, 0, 150, 90, video);
    draw_image_scaled(bots, 310, 0, 160, 90, video);
    draw_image_scaled(bots, 0, 190, 150, 100, video);
    draw_image_scaled(bots, 310, 190, 160, 100, video);
    co_await wait_key(5);

    // randomly scale'n'mirror
    clear(video);
    randomize();
    do {
        const int x1 = random(screen_width);
        const int y1 = random(screen_height);
        const int x2 = random(screen_width);
        const int y2 = random(screen_height);
        draw_image_scaled(bots, x1, y1, x2, y2, video);
        co_await wait_retrace();
    } while (!key_pressed());
    co_await wait_key(1);
}

} // namespace

std::unique_ptr <effect_base> make_scaled_picture() {
    return std::make_unique <scaled_picture>();
}

} // namespace demoscene
