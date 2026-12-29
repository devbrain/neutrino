#include "sprites.hh"
#include "../../bas_program.hh"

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
    static constexpr int nofsprites = 100;

    retrace_task run() override;
};

constexpr std::array <std::uint8_t, 8 * 8> spr{
    0, 0, 0, 1, 1, 0, 0, 0,
    0, 1, 1, 2, 2, 1, 1, 0,
    0, 1, 2, 2, 2, 2, 1, 0,
    1, 2, 2, 2, 2, 2, 2, 1,
    1, 2, 2, 2, 2, 2, 2, 1,
    0, 1, 2, 2, 2, 2, 1, 0,
    0, 1, 1, 2, 2, 1, 1, 0,
    0, 0, 0, 1, 1, 0, 0, 0};

retrace_task ball_sprites::run() {
    setvideo();
    setrgb(1, 20, 20, 30);
    setrgb(2, 30, 30, 40);
    for (int i = 3; i <= 252; ++i) {
        setrgb(static_cast <std::uint8_t>(i), i / 4, 5 + i / 5, 10 + i / 6);
    }
    std::vector <sprite_rec> sprite(nofsprites + 1);
    std::array <std::uint8_t, nofsprites + 1> idxarr1{};
    std::array <std::uint8_t, nofsprites + 1> idxarr2{};
    for (int i = 1; i <= nofsprites; ++i) {
        sprite_rec& s = sprite[static_cast <std::size_t>(i)];
        s.xsize = 8;
        s.ysize = 8;
        s.buf = spr;
        s.seethru = 0;
        idxarr1[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(i * 4);
        idxarr2[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(50 - i * 6);
    }
    std::array <int, 256> stab1{};
    std::array <int, 256> stab2{};
    for (std::size_t i = 0; i < stab1.size(); ++i) {
        const double a = static_cast <double>(i) * 2 * std::numbers::pi / 255;
        stab1[i] = static_cast <int>(std::lround(std::sin(a) * 100)) + 100;
        stab2[i] = static_cast <int>(std::lround(std::cos(a) * 50)) + 50;
    }
    std::vector <std::uint8_t> virscr(screen_pixel_count);
    std::vector <std::uint8_t> bckscr(screen_pixel_count);
    for (int i = 0; i <= 319; ++i) {
        for (int j = 0; j <= 199; ++j) {
            bckscr[static_cast <std::size_t>(j * 320 + i)] = static_cast <std::uint8_t>(3 + (i + j) % 250);
        }
    }
    flip(bckscr, virscr);
    do {
        for (std::size_t i = 1; i <= nofsprites; ++i) {
            const auto a = static_cast <std::size_t>(idxarr1[i]);
            const auto b = static_cast <std::size_t>(idxarr2[i]);
            movesprabs(sprite[i], stab1[a] + stab2[b], 20 + ((stab2[a] + stab1[b]) >> 1));
            idxarr1[i] = static_cast <std::uint8_t>(idxarr1[i] + 1);
            idxarr2[i] = static_cast <std::uint8_t>(idxarr2[i] + 3);
        }
        co_await vretrace();
        for (std::size_t i = 1; i <= nofsprites; ++i) {
            putback(bckscr, virscr, sprite[i]);
        }
        for (std::size_t i = 1; i <= nofsprites; ++i) {
            putsprite(sprite[i], virscr);
        }
        flip(virscr, screen().pixels());
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_ball_sprites() {
    return std::make_unique <ball_sprites>();
}

} // namespace demoscene
