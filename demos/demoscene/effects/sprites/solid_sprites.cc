#include "sprites.hh"
#include "../../runtime/bas_program.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief SPRITES3 by Bas van Gaalen, his sprites demo's third version: 200 solid sprites of 3x3
 *        pixels, lit on their top left, on sums of a sine and a cosine over diagonal bands,
 *        drawn by his unit's sprite routines into a screen in memory and copied to the VGA a
 *        retrace.
 *
 * Each retrace puts the background back where each sprite was drawn, then draws each where it
 * is now, all its pixels. The border colours it sets around its drawing, a measure of its time,
 * are outside the picture here.
 */
class solid_sprites final : public bas_program {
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
            const int band = 4 + std::abs(i - j - 60) % 250;
            background[static_cast <std::size_t>(j * 320 + i)] = static_cast <std::uint8_t>(band);
        }
    }
    flip(background, page);
    do {
        for (std::size_t i = 0; i < sprite_count; ++i) {
            const auto a = static_cast <std::size_t>(phase_a[i]);
            const auto b = static_cast <std::size_t>(phase_b[i]);
            sprites[i].move_to(10 + s1[a] + s2[b], 20 + ((s2[a] + s1[b]) >> 1));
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
