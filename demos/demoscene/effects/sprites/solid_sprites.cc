#include "sprites.hh"
#include "../../bas_program.hh"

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
    static constexpr int nofsprites = 200;

    retrace_task run() override;
};

constexpr std::array <std::uint8_t, 3 * 3> spr{1, 1, 1, 1, 3, 2, 1, 2, 2};

retrace_task solid_sprites::run() {
    setvideo();
    setrgb(2, 20, 30, 20);
    setrgb(3, 30, 40, 30);
    setrgb(1, 40, 50, 40);
    for (int i = 4; i <= 250; ++i) {
        setrgb(static_cast <std::uint8_t>(i), 5 + i / 5, 10 + i / 6, i / 4);
    }
    std::vector <sprite_rec> sprite(nofsprites + 1);
    std::array <std::uint8_t, nofsprites + 1> idxarr1{};
    std::array <std::uint8_t, nofsprites + 1> idxarr2{};
    for (int i = 1; i <= nofsprites; ++i) {
        sprite_rec& s = sprite[static_cast <std::size_t>(i)];
        s.xsize = 3;
        s.ysize = 3;
        s.buf = spr;
        s.seethru = -1;
        idxarr1[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(i * 3);
        idxarr2[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(60 - i * 4);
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
            const int band = 4 + std::abs(i - j - 60) % 250;
            bckscr[static_cast <std::size_t>(j * 320 + i)] = static_cast <std::uint8_t>(band);
        }
    }
    flip(bckscr, virscr);
    do {
        for (std::size_t i = 1; i <= nofsprites; ++i) {
            const auto a = static_cast <std::size_t>(idxarr1[i]);
            const auto b = static_cast <std::size_t>(idxarr2[i]);
            movesprabs(sprite[i], 10 + stab1[a] + stab2[b], 20 + ((stab2[a] + stab1[b]) >> 1));
            idxarr1[i] = static_cast <std::uint8_t>(idxarr1[i] + 2);
            idxarr2[i] = static_cast <std::uint8_t>(idxarr2[i] + 1);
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

std::unique_ptr <effect_base> make_solid_sprites() {
    return std::make_unique <solid_sprites>();
}

} // namespace demoscene
