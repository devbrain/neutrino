#include "sprites.hh"
#include "../../bas_program.hh"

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
 * @brief SPRITES by Bas van Gaalen, his sprites program's second version: ten rings of 17x17
 *        bouncing off the screen's edges at random speeds over a pattern of squares' differences,
 *        which scrolls a pixel to the left a retrace.
 *
 * Each retrace copies the pattern from a pixel further on into a screen in memory, draws the
 * rings there, their black left out, and copies that to the VGA. The copy of the pattern reads
 * as far past its end as it has scrolled: the first sprites' pictures, which the program keeps
 * just after it, show at the end of the bottom line. The pictures are kept at the heap's 8-byte
 * steps and drawn and filled from the start of the paragraph each begins in, so the second's
 * starts on the first's last pixel. The pattern's |x² - y²| is of words, which wrap below 0, and
 * Abs leaves a word as it is: where y is past x it is the wrapped difference's low bits.
 */
class ring_sprites final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pattern(x, y) = 128 + ((x² - y²) mod 2¹⁶ and 127), scrolled 1 a retrace; "
               "ring speed = random(6) - 3, 1 for 0";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SPRITES: ten rings bouncing at random speeds over a scrolling pattern of squares.";
    }

private:
    static constexpr int maxsprites = 10;
    static constexpr int xsize = 17;
    static constexpr int ysize = 17;

    struct sprrec {
        int x = 0;
        int y = 0;
        std::size_t sprseg = 0;     // where in the heap its picture starts
    };

    retrace_task run() override;
};

retrace_task ring_sprites::run() {
    setvideo();
    randomize();
    // The heap after the pattern: the sprites' pictures, 8-byte steps of 289 bytes
    constexpr std::size_t granule = (xsize * ysize + 7) / 8 * 8;
    std::vector <std::uint8_t> bgscr(screen_pixel_count + maxsprites * granule);
    std::vector <std::uint8_t> virscr(screen_pixel_count);
    constexpr int np = 128 / maxsprites;
    for (int i = 0; i <= maxsprites - 1; ++i) {
        int hx = 0;
        int hy = 0;
        int n = 0;
        switch (i % 6) {
            case 0: hx = 23; hy = i * np; n = 0; break;
            case 1: hx = i * np; hy = 23; n = 0; break;
            case 2: hx = i * np; hy = 0; n = 23; break;
            case 3: hx = 23; hy = 0; n = i * np; break;
            case 4: hx = 0; hy = 23; n = i * np; break;
            default: hx = 0; hy = i * np; n = 23; break;
        }
        for (int j = 0; j <= np - 1; ++j) {
            const int k = j >> 1;
            setrgb(static_cast <std::uint8_t>(np * i + j + 1), k + hx, k + hy, k + n);
        }
    }
    for (int i = 1; i <= 128; ++i) {
        setrgb(static_cast <std::uint8_t>(127 + i), i / 3, 20 + i / 5, 20 + i / 7);
    }
    for (int i = 0; i <= 319; ++i) {
        for (int j = 0; j <= 199; ++j) {
            // words: the difference wraps at 16 bits, and Abs of a word is the word, as Turbo
            // Pascal widens it to a Longint first
            const auto difference = static_cast <std::uint16_t>(i * i - j * j);
            const int shade = 128 + (difference & 127);
            bgscr[static_cast <std::size_t>(j * 320 + i)] = static_cast <std::uint8_t>(shade);
        }
    }
    constexpr int hx = xsize >> 1;
    constexpr int hy = ysize >> 1;
    std::array <sprrec, maxsprites + 1> sprite{};
    std::array <int, maxsprites + 1> xsprspd{};
    std::array <int, maxsprites + 1> ysprspd{};
    for (int k = 1; k <= maxsprites; ++k) {
        const auto at = static_cast <std::size_t>(k);
        xsprspd[at] = random(6) - 3;
        if (xsprspd[at] == 0) {
            xsprspd[at] = 1;
        }
        ysprspd[at] = random(6) - 3;
        if (ysprspd[at] == 0) {
            ysprspd[at] = 1;
        }
        sprrec& s = sprite[at];
        s.x = 20 + random(280 - xsize);
        s.y = 20 + random(160 - ysize);
        s.sprseg = (screen_pixel_count + static_cast <std::size_t>(k - 1) * granule) / 16 * 16;
        for (int i = 0; i <= xsize - 1; ++i) {
            for (int j = 0; j <= ysize - 1; ++j) {
                const int l = (i - hx) * (i - hx) + (j - hy) * (j - hy);
                const bool ring = l < hx * hx && l > hx * hx / 8;
                bgscr[s.sprseg + static_cast <std::size_t>(j * xsize + i)] =
                    ring ? static_cast <std::uint8_t>(k % np + np * (k - 1)) : std::uint8_t{0};
            }
        }
    }
    std::size_t offs = 0;
    do {
        std::copy_n(bgscr.begin() + static_cast <std::ptrdiff_t>(offs), screen_pixel_count, virscr.begin());
        offs = (offs + 1) % 320;
        co_await vretrace();
        for (std::size_t i = 1; i <= maxsprites; ++i) {
            sprrec& s = sprite[i];
            for (int row = 0; row < ysize; ++row) {
                for (int column = 0; column < xsize; ++column) {
                    const std::uint8_t c = bgscr[s.sprseg + static_cast <std::size_t>(row * xsize + column)];
                    if (c != 0) {
                        virscr[static_cast <std::size_t>((s.y + row) * 320 + s.x + column)] = c;
                    }
                }
            }
            s.x += xsprspd[i];
            if (s.x < 10 || s.x > 310 - xsize) {
                xsprspd[i] = -xsprspd[i];
            }
            s.y += ysprspd[i];
            if (s.y < 10 || s.y > 190 - ysize) {
                ysprspd[i] = -ysprspd[i];
            }
        }
        flip(virscr, screen().pixels());
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_ring_sprites() {
    return std::make_unique <ring_sprites>();
}

} // namespace demoscene
