#include "sprites.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/pascal_program.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Sprites over a background kept in memory: each retrace the background is put back under
 *        every sprite, every sprite is drawn at its new place, and the page goes to the screen.
 *
 * 200 solid sprites of 3x3 pixels, lit on their top left, move on sums of a sine and a cosine:
 * sprite n is at (10 + s₁(a) + s₂(b), 20 + (s₂(a) + s₁(b))/2), s₁ = 100 + 100·sin and s₂ = 50 +
 * 50·cos over 255 steps, its phases a and b starting at 3n and 60 - 4n and stepping by 2 and 1 a
 * retrace. The background, diagonal bands 4 + |x - y - 60| mod 250, is drawn once into a copy of
 * its own. A retrace copies it back where each sprite was last drawn on a page in memory, draws
 * each sprite there, all its pixels, and copies the page to the VGA.
 *
 * Port notes: SPRITES3 by Bas van Gaalen, his sprites demo's third version, on his unit's sprite
 * routines. The border colours it set around its drawing, to time it, are not shown.
 */
class solid_sprites final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "sprite: (10 + s₁(a) + s₂(b), 20 + (s₂(a) + s₁(b))/2), a ← a + 2, b ← b + 1; "
               "s₁ = 100 + 100·sin, s₂ = 50 + 50·cos";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SPRITES3: 200 solid 3x3 sprites on sums of a sine and a cosine over diagonal bands.";
    }

private:
    static constexpr std::size_t sprite_count = 200;

    retrace_task run() override;
};

constexpr std::array <std::uint8_t, 3 * 3> solid{1, 1, 1, 1, 3, 2, 1, 2, 2};

retrace_task solid_sprites::run() {
    set_mode_13h();
    screen().set_palette_color(2, dac_color(20, 30, 20));
    screen().set_palette_color(3, dac_color(30, 40, 30));
    screen().set_palette_color(1, dac_color(40, 50, 40));
    for (int i = 4; i <= 250; ++i) {
        screen().set_palette_color(i, dac_color(5 + i / 5, 10 + i / 6, i / 4));
    }
    std::vector <sprite> sprites(sprite_count);
    std::array <std::uint8_t, sprite_count> phase_a{};
    std::array <std::uint8_t, sprite_count> phase_b{};
    for (std::size_t i = 0; i < sprite_count; ++i) {
        const int n = static_cast <int>(i) + 1;    // the sprites' phases count them from 1
        sprite& s = sprites[i];
        s.width = 3;
        s.height = 3;
        s.pixels = solid;
        s.color_key = -1;
        phase_a[i] = static_cast <std::uint8_t>(n * 3);
        phase_b[i] = static_cast <std::uint8_t>(60 - n * 4);
    }
    std::array <int, 256> wide_sine{};
    std::array <int, 256> narrow_cosine{};
    fill_sine_table(wide_sine, {.amplitude = 100, .offset = 100, .period = 255});
    fill_sine_table(narrow_cosine, {.amplitude = 50, .offset = 50, .period = 255, .shape = wave::cosine});
    std::vector <std::uint8_t> page(screen_pixel_count);
    std::vector <std::uint8_t> background(screen_pixel_count);
    for (int i = 0; i < screen_width; ++i) {
        for (int j = 0; j < screen_height; ++j) {
            const int band = 4 + std::abs(i - j - 60) % 250;
            background[static_cast <std::size_t>(j * screen_width + i)] = static_cast <std::uint8_t>(band);
        }
    }
    flip(background, page);
    do {
        for (std::size_t i = 0; i < sprite_count; ++i) {
            const auto a = static_cast <std::size_t>(phase_a[i]);
            const auto b = static_cast <std::size_t>(phase_b[i]);
            sprites[i].move_to(10 + wide_sine[a] + narrow_cosine[b], 20 + ((narrow_cosine[a] + wide_sine[b]) >> 1));
            phase_a[i] = static_cast <std::uint8_t>(phase_a[i] + 2);
            phase_b[i] = static_cast <std::uint8_t>(phase_b[i] + 1);
        }
        co_await wait_retrace();
        for (const sprite& s : sprites) {
            erase_sprite(background, page, s);
        }
        for (sprite& s : sprites) {
            draw_sprite(s, page);
        }
        flip(page, screen().pixels());
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_solid_sprites() {
    return std::make_unique <solid_sprites>();
}

} // namespace demoscene
