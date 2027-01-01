#include "sprites.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/pascal_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Sprites over a background kept in memory: each retrace the background is put back under
 *        every ball, every ball is drawn at its new place, and the page goes to the screen.
 *
 * 100 balls of 8x8 move on sums of a sine and a cosine: ball n is at (s₁(a) + s₂(b), 20 + (s₂(a) +
 * s₁(b))/2), s₁ = 100 + 100·sin and s₂ = 50 + 50·cos over 255 steps, its phases a and b starting
 * at 4n and 50 - 6n and stepping by 1 and 3 a retrace. The background, a diagonal gradient 3 +
 * (x + y) mod 250, is drawn once into a copy of its own. A retrace copies it back where each ball
 * was last drawn on a page in memory, draws each ball there, its colour 0 left out, and copies the
 * page to the VGA.
 *
 * Port notes: SPRITES1 by Bas van Gaalen, his sprites demo's first version, on his unit's sprite
 * routines. The border colours it set around its drawing, to time it, are not shown.
 */
class ball_sprites final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "ball: (s₁(a) + s₂(b), 20 + (s₂(a) + s₁(b))/2), a ← a + 1, b ← b + 3; "
               "s₁ = 100 + 100·sin, s₂ = 50 + 50·cos";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SPRITES1: 100 balls on sums of a sine and a cosine over a diagonal gradient.";
    }

private:
    static constexpr std::size_t sprite_count = 100;

    retrace_task run() override;
};

constexpr std::array <std::uint8_t, 8 * 8> ball{
    0, 0, 0, 1, 1, 0, 0, 0,
    0, 1, 1, 2, 2, 1, 1, 0,
    0, 1, 2, 2, 2, 2, 1, 0,
    1, 2, 2, 2, 2, 2, 2, 1,
    1, 2, 2, 2, 2, 2, 2, 1,
    0, 1, 2, 2, 2, 2, 1, 0,
    0, 1, 1, 2, 2, 1, 1, 0,
    0, 0, 0, 1, 1, 0, 0, 0};

retrace_task ball_sprites::run() {
    set_mode_13h();
    screen().set_palette_color(1, dac_color(20, 20, 30));
    screen().set_palette_color(2, dac_color(30, 30, 40));
    for (int i = 3; i <= 252; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, 5 + i / 5, 10 + i / 6));
    }
    std::vector <sprite> sprites(sprite_count);
    std::array <std::uint8_t, sprite_count> phase_a{};
    std::array <std::uint8_t, sprite_count> phase_b{};
    for (std::size_t i = 0; i < sprite_count; ++i) {
        const int n = static_cast <int>(i) + 1;    // the sprites' phases count them from 1
        sprite& s = sprites[i];
        s.width = 8;
        s.height = 8;
        s.pixels = ball;
        s.color_key = 0;
        phase_a[i] = static_cast <std::uint8_t>(n * 4);
        phase_b[i] = static_cast <std::uint8_t>(50 - n * 6);
    }
    std::array <int, 256> wide_sine{};
    std::array <int, 256> narrow_cosine{};
    fill_sine_table(wide_sine, {.amplitude = 100, .offset = 100, .period = 255});
    fill_sine_table(narrow_cosine, {.amplitude = 50, .offset = 50, .period = 255, .shape = wave::cosine});
    std::vector <std::uint8_t> page(screen_pixel_count);
    std::vector <std::uint8_t> background(screen_pixel_count);
    for (int i = 0; i < screen_width; ++i) {
        for (int j = 0; j < screen_height; ++j) {
            background[static_cast <std::size_t>(j * screen_width + i)] = static_cast <std::uint8_t>(3 + (i + j) % 250);
        }
    }
    flip(background, page);
    do {
        for (std::size_t i = 0; i < sprite_count; ++i) {
            const auto a = static_cast <std::size_t>(phase_a[i]);
            const auto b = static_cast <std::size_t>(phase_b[i]);
            sprites[i].move_to(wide_sine[a] + narrow_cosine[b], 20 + ((narrow_cosine[a] + wide_sine[b]) >> 1));
            phase_a[i] = static_cast <std::uint8_t>(phase_a[i] + 1);
            phase_b[i] = static_cast <std::uint8_t>(phase_b[i] + 3);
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

std::unique_ptr <effect_base> make_ball_sprites() {
    return std::make_unique <ball_sprites>();
}

} // namespace demoscene
