#include "plasmas.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/pascal_program.hh"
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
[[nodiscard]] dac_palette three_sine_palette() {
    namespace tp = turbo_pascal;
    const double pi = tp::software_real(std::numbers::pi);
    const auto level = [](double wave) { return 32 + static_cast <int>(std::trunc(tp::software_product(31, wave))); };
    dac_palette entries{};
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
 * @brief A table plasma in mode 13h, each cell checkered in two shades.
 *
 * Cell (x, y) of 70 by 80 takes c = S[x + S[y + i]] + S[y + S[j]], one sine table for both
 * terms, every index and the sum a byte; i and j rise by 1 each retrace. A cell is 4x2 pixels,
 * its top row c, c, c + 16, c + 16 and its bottom row the other way round, so each cell is a
 * checker of 2x1 pieces in c and in c + 16, 16 entries further along. The cells fill columns
 * 20 to 299 and rows 17 to 176. PLASMA3's palette is two ramps, each up and back down, teal then
 * pink; GFXFX2's PLASMA2 draws the same plasma under three sines: entry i is
 * 32 + 31·sin(iπ/128), 32 + 31·sin(2iπ/128) and 32 + 31·cos(4iπ/128), truncated.
 *
 * Port notes: PLASMA3 by Bas van Gaalen (1994) and GFXFX2's PLASMA2 (1995). c + 16 is one 16-bit
 * add over the pair's two bytes, so where c + 16 passes 255 the second pixel of its pair is one
 * more, as the program's add carried. P starts the other program, as starting it would: PLASMA2
 * from PLASMA3, PLASMA3 from PLASMA2.
 */
class checker_plasma final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = stab[(stab[i + y] + x) mod 256] + stab[(stab[j] + y) mod 256], checkered with c + 16";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return m_three_sine_palette
                   ? "PLASMA2 (1995): PLASMA3's plasma under a palette of three sines, the blue's four times the "
                     "red's frequency."
                   : "PLASMA3: the table plasma in mode 13h, each cell checkered in two shades.";
    }

private:
    retrace_task run() override;
    void gallery_keys(const neutrino::input_snapshot& in) override;

    bool m_three_sine_palette = false;      // the program run: PLASMA2, or PLASMA3
    bool m_other_asked = false;             // P: the other program starts once the pass is done
};

void checker_plasma::gallery_keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        m_other_asked = true;
    }
}

retrace_task checker_plasma::run() {
    if (m_other_asked) {
        m_three_sine_palette = !m_three_sine_palette;
        m_other_asked = false;
    }
    set_mode_13h();
    if (m_three_sine_palette) {
        screen().set_palette(0, three_sine_palette());
    } else {
        set_mirrored_ramps(screen(), [](int x) { return dac_color(x / 4, x / 2, x / 2); },
                           [](int x) { return dac_color(x, x / 4, x / 2); });
    }
    std::array <std::uint8_t, 256> sine{};
    // Pascal's Round, its 256 wrapping to 0 in the byte
    fill_sine_table(sine, {.amplitude = 128, .offset = 128, .period = 255});
    std::uint8_t x_phase = 50;
    std::uint8_t y_phase = 90;
    const std::span <std::uint8_t> pixels = screen().pixels();
    do {
        co_await wait_retrace();
        ++x_phase;
        ++y_phase;
        std::size_t cell = 5 * 64 + 5 * 64 * 16 + 20;
        for (int row = 5; row < 85; ++row) {
            const std::uint8_t x_shift = sine[static_cast <std::uint8_t>(x_phase + row)];
            const std::uint8_t y_shift = sine[y_phase];
            for (int column = 10; column < 80; ++column) {
                const auto c = static_cast <std::uint8_t>(sine[static_cast <std::uint8_t>(x_shift + column)] +
                                                          sine[static_cast <std::uint8_t>(y_shift + row)]);
                // pair = c:c, and pair + 0x1010 for the other shade, its carry into the high byte
                const auto pair = static_cast <std::uint16_t>(c << 8 | c);
                const auto other_pair = static_cast <std::uint16_t>(pair + 0x1010);
                const auto put = [&](std::size_t at, std::uint16_t v) {
                    pixels[at] = static_cast <std::uint8_t>(v);
                    pixels[at + 1] = static_cast <std::uint8_t>(v >> 8);
                };
                put(cell, pair);
                put(cell + 2, other_pair);
                put(cell + 320, other_pair);
                put(cell + 322, pair);
                cell += 4;
            }
            cell += 360;
        }
    } while (!key_pressed() && !m_other_asked);
}

} // namespace

std::unique_ptr <effect_base> make_checker_plasma() {
    return std::make_unique <checker_plasma>();
}

} // namespace demoscene
