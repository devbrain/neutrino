#include "plasmas.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/bas_program.hh"
#include "../../runtime/turbo_pascal_real.hh"
#include "../../screen/palette.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/// PLASMA2's palette: entry i is 32 + Trunc(31·Sin(iπ/128)), 32 + Trunc(31·Sin(2iπ/128)) and
/// 32 + Trunc(31·Cos(4iπ/128)), in Turbo Pascal's software Reals, whose sines and cosines of the
/// quarter turns fall short of 1, so each channel peaks at 62 and bottoms at 2, where doubles give
/// 63 and 1.
[[nodiscard]] std::array <dac_color, 256> gfxfx2_plasma2_palette() {
    namespace tp = turbo_pascal;
    const double pi = tp::software_real(std::numbers::pi);
    const auto level = [](double wave) { return 32 + static_cast <int>(std::trunc(tp::software_product(31, wave))); };
    std::array <dac_color, 256> entries{};
    for (int i = 0; i < 256; ++i) {
        const double turn = tp::software_product(i, pi);
        entries[static_cast <std::size_t>(i)] = {
            level(tp::software_sin(tp::software_ratio(turn, 128))),
            level(tp::software_sin(tp::software_ratio(tp::software_product(turn, 2), 128))),
            level(tp::software_cos(tp::software_ratio(tp::software_product(turn, 4), 128)))};
    }
    return entries;
}

/**
 * @brief PLASMA3 by Bas van Gaalen: the table plasma in mode 13h, each cell a 4x2 block that
 *        checkers its colour c with c + 16 in 2x2 squares, 70 cells by 80 in the middle of the
 *        screen, under a palette of a teal ramp up and down, then a pink one; and GFXFX2's
 *        PLASMA2 of 1995, the same plasma under a palette of three sines.
 *
 * c + 16 is one 16-bit add over the cell's two bytes, so where c + 16 passes 255 the second
 * pixel of its pair is one more, as the program's add carried. The programs ran until a key; one
 * that ends starts again here. P starts the other program, as starting it would: PLASMA2 from
 * PLASMA3, PLASMA3 from PLASMA2. PLASMA2's first pass is at its first retrace, as PLASMA3's is
 * once the CRT unit it uses has timed its delays.
 */
class checker_plasma final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = stab[(stab[i + y] + x) mod 256] + stab[(stab[j] + y) mod 256], checkered with c + 16";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return m_plasma2 ? "PLASMA2 (1995): PLASMA3's plasma under a palette of three sines, the blue's four times "
                           "the red's frequency."
                         : "PLASMA3: the table plasma in mode 13h, each cell checkered in two shades.";
    }

private:
    retrace_task run() override;
    void gallery_keys(const neutrino::input_snapshot& in) override;

    bool m_plasma2 = false;                 // the program run: PLASMA2, or PLASMA3
    bool m_other_asked = false;             // P: the other program starts once the pass is done
};

void checker_plasma::gallery_keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        m_other_asked = true;
    }
}

retrace_task checker_plasma::run() {
    if (m_other_asked) {
        m_plasma2 = !m_plasma2;
        m_other_asked = false;
    }
    set_mode_13h();
    if (m_plasma2) {
        screen().set_palette(0, gfxfx2_plasma2_palette());
    } else {
        set_mirrored_ramps(screen(), [](int x) { return dac_color(x / 4, x / 2, x / 2); },
                           [](int x) { return dac_color(x, x / 4, x / 2); });
    }
    std::array <std::uint8_t, 256> sine{};
    // Pascal's Round, its 256 wrapping to 0 in the byte
    fill_sine_table(sine, {.amplitude = 128, .offset = 128, .period = 255});
    std::uint8_t i1 = 50;
    std::uint8_t j1 = 90;
    const std::span <std::uint8_t> pixels = screen().pixels();
    do {
        co_await wait_retrace();
        ++i1;
        ++j1;
        std::size_t di = 5 * 64 + 5 * 64 * 16 + 20;
        for (int si = 5; si < 85; ++si) {
            const std::uint8_t dl = sine[static_cast <std::uint8_t>(i1 + si)];
            const std::uint8_t dh = sine[j1];
            for (int cx = 10; cx < 80; ++cx) {
                const auto c = static_cast <std::uint8_t>(sine[static_cast <std::uint8_t>(dl + cx)] +
                                                          sine[static_cast <std::uint8_t>(dh + si)]);
                // ax = c:c, and ax + 0x1010 for the other shade, its carry into the high byte
                const auto ax = static_cast <std::uint16_t>(c << 8 | c);
                const auto bx = static_cast <std::uint16_t>(ax + 0x1010);
                const auto put = [&](std::size_t at, std::uint16_t v) {
                    pixels[at] = static_cast <std::uint8_t>(v);
                    pixels[at + 1] = static_cast <std::uint8_t>(v >> 8);
                };
                put(di, ax);
                put(di + 2, bx);
                put(di + 320, bx);
                put(di + 322, ax);
                di += 4;
            }
            di += 360;
        }
    } while (!key_pressed() && !m_other_asked);
}

} // namespace

std::unique_ptr <effect_base> make_checker_plasma() {
    return std::make_unique <checker_plasma>();
}

} // namespace demoscene
