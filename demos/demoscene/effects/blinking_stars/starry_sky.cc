#include "blinking_stars.hh"
#include "star_bands.hh"
#include "../../runtime/pascal_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Blinking stars made by palette bands: a star's cross is drawn at its band plus its
 *        phase, so stepping the phase alone brightens and fades it.
 *
 * The palette holds six bands of 30 entries, red, green, blue, yellow, cyan and white: 1 to 10
 * rise in steps of 6 to 60, 11 to 20 fall back, 21 to 30 are black. Each of 100 stars waits a
 * random 0 to 19 passes, then lights at a random place in a random band. A pass draws each lit
 * star's 5 by 5 cross, each pixel the cross's value plus the band and the phase, so a pixel runs
 * that many phases ahead, and moves the star a phase on. Up to phase 10 the middle leads; after
 * it the cross turns inside out, and the arms' ends go black first. After 21 phases the star goes
 * out, its last cross drawn in the band's black, and waits again. Nothing is cleared, so a star
 * drawn over another leaves its pixels.
 *
 * Port notes: GFXFX2's STARS by Bas van Gaalen (1995). A pass takes two retraces. randomize
 * seeds the random numbers from the time of day, which starts the same here each time, so the
 * first sky is always the same; Enter ends a run, and the next lights a new sky.
 */
class starry_sky final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel = cross[phase > 10, x, y] + 30·random(6) + phase, phase 0..20; bands of 10 up, 10 down, 10 black";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "STARS (1995): 100 stars lighting up at random, brightening and fading in six colours.";
    }

private:
    static constexpr int star_count = 100;

    struct star {
        int x = 0;
        int y = 0;
        int phase = 0;
        int band_first = 0;
        int wait = 0;
        bool active = false;
    };

    retrace_task run() override;
};

retrace_task starry_sky::run() {
    set_mode_13h();
    screen().set_palette(0, star_bands::band_palette);
    randomize();
    std::array <star, star_count> stars{};
    for (star& s : stars) {
        s.wait = random(20);
    }
    const auto pixels = screen().pixels();
    do {
        co_await wait_retrace();
        co_await wait_retrace();
        for (star& s : stars) {
            --s.wait;
            if (!s.active && s.wait < 0) {
                s.active = true;
                s.phase = 0;
                s.band_first = 30 * random(6);
                s.x = random(315);
                s.y = random(195);
            }
        }
        for (star& s : stars) {
            if (!s.active) {
                continue;
            }
            const auto& cross = star_bands::crosses[s.phase > 10 ? 1 : 0];
            for (std::size_t x = 0; x < 5; ++x) {
                for (std::size_t y = 0; y < 5; ++y) {
                    const std::uint8_t ahead = cross[y * 5 + x];
                    if (ahead > 0) {
                        const std::size_t at = (static_cast <std::size_t>(s.y) + y) * screen_width +
                                               static_cast <std::size_t>(s.x) + x;
                        pixels[at] = static_cast <std::uint8_t>(ahead + s.band_first + s.phase);
                    }
                }
            }
            if (++s.phase == 21) {
                s.active = false;
                s.wait = random(20);
            }
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_starry_sky() {
    return std::make_unique <starry_sky>();
}

} // namespace demoscene
