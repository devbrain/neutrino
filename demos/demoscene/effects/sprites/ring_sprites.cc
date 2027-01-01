#include "sprites.hh"
#include "../../raster/draw_picture.hh"
#include "../../runtime/pascal_program.hh"

#include <euler/coordinates/point2.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Sprites over a scrolling background: each retrace the background is copied from a pixel
 *        further on into a page in memory, the sprites are drawn over it, and the page goes to
 *        the screen.
 *
 * The background is a pattern of squares' differences, 128 + ((x² - y²) and 127), drawn once into
 * memory. Copying it from offset s, which grows by one a retrace and wraps at 320, scrolls it a
 * pixel to the left a retrace, each row's end filled from the start of the row below. Ten rings of
 * 17x17, each in a colour of its own, are drawn over it with their black left out, and each moves
 * by its random speeds, from -3 to 2 and never 0, turning back near the screen's edges.
 *
 * Port notes: SPRITES by Bas van Gaalen, his sprites program's second version. The copy reads as
 * far past the pattern's end as it has scrolled, so the rings' pictures, which the program keeps
 * just after it, show at the end of the bottom line. The pictures are kept at the heap's 8-byte
 * steps but drawn and filled from the start of the 16-byte paragraph each begins in, so the
 * second's starts on the first's last pixel. x² - y² is a word, which wraps below 0, and Abs
 * leaves a word as it is.
 */
class ring_sprites final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pattern(x, y) = 128 + ((x² - y²) mod 2¹⁶ and 127), scrolled 1 a retrace; "
               "ring speed = random(6) - 3, 1 for 0";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SPRITES: ten rings bouncing at random speeds over a scrolling pattern of squares.";
    }

private:
    static constexpr int ring_count = 10;
    static constexpr int ring_width = 17;
    static constexpr int ring_height = 17;

    struct ring {
        euler::point2i at{};
        std::size_t picture = 0;    // where in the heap its picture starts
    };

    retrace_task run() override;
};

retrace_task ring_sprites::run() {
    set_mode_13h();
    randomize();
    // The heap after the pattern: the rings' pictures, 8-byte steps of 289 bytes
    constexpr std::size_t picture_bytes = (ring_width * ring_height + 7) / 8 * 8;
    std::vector <std::uint8_t> background(screen_pixel_count + ring_count * picture_bytes);
    std::vector <std::uint8_t> page(screen_pixel_count);
    constexpr int shades = 128 / ring_count;
    for (int i = 0; i < ring_count; ++i) {
        int red = 0;
        int green = 0;
        int blue = 0;
        switch (i % 6) {
            case 0: red = 23; green = i * shades; blue = 0; break;
            case 1: red = i * shades; green = 23; blue = 0; break;
            case 2: red = i * shades; green = 0; blue = 23; break;
            case 3: red = 23; green = 0; blue = i * shades; break;
            case 4: red = 0; green = 23; blue = i * shades; break;
            default: red = 0; green = i * shades; blue = 23; break;
        }
        for (int j = 0; j < shades; ++j) {
            const int k = j >> 1;
            screen().set_palette_color(shades * i + j + 1, dac_color(k + red, k + green, k + blue));
        }
    }
    for (int i = 1; i <= 128; ++i) {
        screen().set_palette_color(127 + i, dac_color(i / 3, 20 + i / 5, 20 + i / 7));
    }
    for (int i = 0; i < screen_width; ++i) {
        for (int j = 0; j < screen_height; ++j) {
            // words: the difference wraps at 16 bits, and Abs of a word is the word, as Turbo
            // Pascal widens it to a Longint first
            const auto difference = static_cast <std::uint16_t>(i * i - j * j);
            const int shade = 128 + (difference & 127);
            background[static_cast <std::size_t>(j * screen_width + i)] = static_cast <std::uint8_t>(shade);
        }
    }
    constexpr int centre_x = ring_width >> 1;
    constexpr int centre_y = ring_height >> 1;
    std::array <ring, ring_count> rings{};
    std::array <int, ring_count> speed_x{};
    std::array <int, ring_count> speed_y{};
    for (int k = 0; k < ring_count; ++k) {
        const auto at = static_cast <std::size_t>(k);
        speed_x[at] = random(6) - 3;
        if (speed_x[at] == 0) {
            speed_x[at] = 1;
        }
        speed_y[at] = random(6) - 3;
        if (speed_y[at] == 0) {
            speed_y[at] = 1;
        }
        ring& r = rings[at];
        r.at.x = 20 + random(280 - ring_width);
        r.at.y = 20 + random(160 - ring_height);
        r.picture = (screen_pixel_count + at * picture_bytes) / 16 * 16;
        for (int i = 0; i < ring_width; ++i) {
            for (int j = 0; j < ring_height; ++j) {
                const int squared_distance = euler::length_squared(euler::vec2i(i - centre_x, j - centre_y));
                const bool on_ring = squared_distance < centre_x * centre_x &&
                                     squared_distance > centre_x * centre_x / 8;
                background[r.picture + static_cast <std::size_t>(j * ring_width + i)] =
                    on_ring ? static_cast <std::uint8_t>((k + 1) % shades + shades * k) : std::uint8_t{0};
            }
        }
    }
    std::size_t scroll = 0;
    do {
        std::copy_n(background.begin() + static_cast <std::ptrdiff_t>(scroll), screen_pixel_count, page.begin());
        scroll = (scroll + 1) % screen_width;
        co_await wait_retrace();
        for (std::size_t i = 0; i < ring_count; ++i) {
            ring& r = rings[i];
            const picture_view ring_picture{
                ring_width, ring_height,
                std::span <const std::uint8_t>(background).subspan(r.picture, ring_width * ring_height)};
            draw_picture(page, screen_width, r.at.x, r.at.y, ring_picture, {.op = picture_op::keyed, .key = 0});
            r.at.x += speed_x[i];
            if (r.at.x < 10 || r.at.x > 310 - ring_width) {
                speed_x[i] = -speed_x[i];
            }
            r.at.y += speed_y[i];
            if (r.at.y < 10 || r.at.y > 190 - ring_height) {
                speed_y[i] = -speed_y[i];
            }
        }
        flip(page, screen().pixels());
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_ring_sprites() {
    return std::make_unique <ring_sprites>();
}

} // namespace demoscene
