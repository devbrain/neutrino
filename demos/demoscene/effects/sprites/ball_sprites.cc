#include "sprites.hh"
#include "../../runtime/bas_program.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief SPRITES1 by Bas van Gaalen, his sprites demo's first version: 100 balls of 8x8 on sums
 *        of a sine and a cosine over a diagonal gradient, drawn by his unit's sprite routines
 *        into a screen in memory and copied to the VGA a retrace.
 *
 * Each retrace puts the background back where each ball was drawn, then draws each where it is
 * now, its colour 0 left out. The border colours it sets around its drawing, a measure of its
 * time, are outside the picture here.
 */
class ball_sprites final : public bas_program {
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
    std::array <int, 256> s1{};
    std::array <int, 256> s2{};
    for (std::size_t i = 0; i < s1.size(); ++i) {
        const double a = static_cast <double>(i) * 2 * std::numbers::pi / 255;
        s1[i] = static_cast <int>(std::lround(std::sin(a) * 100)) + 100;
        s2[i] = static_cast <int>(std::lround(std::cos(a) * 50)) + 50;
    }
    std::vector <std::uint8_t> page(screen_pixel_count);
    std::vector <std::uint8_t> background(screen_pixel_count);
    for (int i = 0; i <= 319; ++i) {
        for (int j = 0; j <= 199; ++j) {
            background[static_cast <std::size_t>(j * 320 + i)] = static_cast <std::uint8_t>(3 + (i + j) % 250);
        }
    }
    flip(background, page);
    do {
        for (std::size_t i = 0; i < sprite_count; ++i) {
            const auto a = static_cast <std::size_t>(phase_a[i]);
            const auto b = static_cast <std::size_t>(phase_b[i]);
            sprites[i].move_to(s1[a] + s2[b], 20 + ((s2[a] + s1[b]) >> 1));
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
