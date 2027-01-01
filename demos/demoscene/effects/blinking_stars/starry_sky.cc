#include "blinking_stars.hh"
#include "../../runtime/bas_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/// The star's 5x5 shapes, indexed by column, then row: a small cross while it brightens, its
/// arms' ends brightest while it fades.
constexpr std::array <std::array <std::array <std::uint8_t, 5>, 5>, 2> bitmask{{
    {{{0, 0, 1, 0, 0}, {0, 0, 3, 0, 0}, {1, 3, 6, 3, 1}, {0, 0, 3, 0, 0}, {0, 0, 1, 0, 0}}},
    {{{0, 0, 6, 0, 0}, {0, 0, 3, 0, 0}, {6, 3, 1, 3, 6}, {0, 0, 3, 0, 0}, {0, 0, 6, 0, 0}}},
}};

/**
 * @brief GFXFX2's STARS by Bas van Gaalen (1995), his "starry sky": 100 stars that light up at
 *        random places, brighten and fade through 21 steps, each in one of six colours.
 *
 * Each star waits a random 0 to 19 passes, then lights at a random place, in a random one of six
 * palette bands of 30: 10 entries up to 60, 10 down, 10 black. A pass draws each lit star's cross
 * at its phase, the mask's values plus its band and phase, and moves it a phase on; after 21 it
 * goes out, its last cross drawn in the band's black, and waits again. Nothing is cleared, so a
 * star drawn over another leaves its pixels. A pass takes two retraces. Its random numbers are
 * seeded from the time of day; here the run's starts at 12:00:00.00, so the first sky is always
 * the same, and Enter, which ends a run, lights the next. The program ran until a key; one that
 * ends starts again here. STARS2, its earlier version on crt, puts a star out a phase sooner, so
 * a dim dot stays at its centre.
 */
class starry_sky final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel = mask[phase > 10, x, y] + 30·random(6) + phase, phase 0..20; bands of 10 up, 10 down, 10 black";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "STARS (1995): 100 stars lighting up at random, brightening and fading in six colours.";
    }

private:
    static constexpr int f = 6;             // the palette's step
    static constexpr int star_count = 100;

    struct star {
        int xp = 0;
        int yp = 0;
        int phase = 0;
        int col = 0;
        int dur = 0;
        bool active = false;
    };

    retrace_task run() override;
};

retrace_task starry_sky::run() {
    set_mode_13h();
    for (int i = 1; i <= 10; ++i) {
        const int c = f * i;
        const std::array <dac_color, 6> bands{
            dac_color(c, 0, 0), dac_color(0, c, 0), dac_color(0, 0, c),
            dac_color(c, c, 0), dac_color(0, c, c), dac_color(c, c, c)};
        for (int band = 0; band < 6; ++band) {
            screen().set_palette_color(30 * band + i, bands[static_cast <std::size_t>(band)]);
            screen().set_palette_color(30 * band + 21 - i, bands[static_cast <std::size_t>(band)]);
            screen().set_palette_color(30 * band + 20 + i, dac_color(0, 0, 0));
        }
    }
    randomize();
    std::array <star, star_count> stars{};
    for (star& s : stars) {
        s.dur = random(20);
    }
    const auto pixels = screen().pixels();
    do {
        co_await wait_retrace();
        co_await wait_retrace();
        for (star& s : stars) {
            --s.dur;
            if (!s.active && s.dur < 0) {
                s.active = true;
                s.phase = 0;
                s.col = 30 * random(6);
                s.xp = random(315);
                s.yp = random(195);
            }
        }
        for (star& s : stars) {
            if (!s.active) {
                continue;
            }
            const auto& mask = bitmask[s.phase > 10 ? 1 : 0];
            for (std::size_t x = 0; x < 5; ++x) {
                for (std::size_t y = 0; y < 5; ++y) {
                    if (mask[x][y] > 0) {
                        const std::size_t at = (static_cast <std::size_t>(s.yp) + y) * screen_width +
                                               static_cast <std::size_t>(s.xp) + x;
                        pixels[at] = static_cast <std::uint8_t>(mask[x][y] + s.col + s.phase);
                    }
                }
            }
            if (++s.phase == 21) {
                s.active = false;
                s.dur = random(20);
            }
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_starry_sky() {
    return std::make_unique <starry_sky>();
}

} // namespace demoscene
