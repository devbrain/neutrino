#include "plasmas.hh"
#include "table_plasma.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/video/image/palette.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A table plasma in Mode Q, the VGA chained at 256x256, under a palette of three sines.
 *
 * Cell (x, y) takes c = S1[x + S1[y + i]] + S2[y + S2[j]], every index and the sum a byte, for x
 * from 0 to 254 in steps of 2 and y from 0 to 252 in steps of 4; i falls by 2 and j rises by 1
 * each retrace. Each cell is 2x2 pixels, 128 cells across the screen and 64 down from row 70.
 * Entry x of the palette is 32 + 31·sin(xπ/128), 32 + 31·sin(2xπ/128) and
 * 32 + 31·cos(3xπ/128), truncated. The 256x256 screen fills the display, as the mode's timing
 * spreads it.
 *
 * Port notes: PLASMAT by Bas van Gaalen (1995). The palette's sines are the program's Reals',
 * which fall a hair short of 1 and -1 at their peaks. Enter ends it, and it starts again.
 */
class mode_q_plasma final : public screen_effect {
public:
    mode_q_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = S1[(x + S1[y + i]) mod 256] + S2[(y + S2[j]) mod 256], i -= 2, j += 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMAT: the table plasma in Mode Q, 256x256, under a palette of three sines.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void start();

    std::uint8_t m_x_phase = 0;
    std::uint8_t m_y_phase = 0;
};

mode_q_plasma::mode_q_plasma()
    : screen_effect(mode_q, frame_start::keep) {
    for (int x = 0; x < 256; ++x) {
        const double a = x * euler::constants <double>::pi;
        // Turbo Pascal's software sine and cosine stop a hair short of 1 and -1, so 31 times one at
        // a peak truncates to 30
        const auto component = [](double v) {
            const int t = euler::abs(v) == 1.0 ? (v > 0 ? 30 : -30) : static_cast <int>(euler::trunc(31 * v));
            return static_cast <std::uint8_t>(32 + t);
        };
        screen().set_palette_color(x, dac_color(component(std::sin(a / 128)), component(std::sin(a * 2 / 128)),
                                                component(std::cos(a * 3 / 128))));
    }
    start();
}

void mode_q_plasma::start() {
    screen().clear();
    m_x_phase = 0;
    m_y_phase = 0;
}

void mode_q_plasma::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void mode_q_plasma::frame() {
    using table_plasma::sine_table;
    using table_plasma::cosine_table;
    const auto pixels = screen().pixels();
    m_x_phase = static_cast <std::uint8_t>(m_x_phase + 254);
    m_y_phase = static_cast <std::uint8_t>(m_y_phase + 1);
    const auto width = static_cast <std::size_t>(screen().width());
    std::size_t cell = 70 * width;
    std::uint8_t row = 0;
    do {
        const std::uint8_t x_shift = sine_table[static_cast <std::uint8_t>(row + m_x_phase)];
        const std::uint8_t y_shift = cosine_table[m_y_phase];
        std::uint8_t column = 0;
        do {
            const auto c = static_cast <std::uint8_t>(sine_table[static_cast <std::uint8_t>(column + x_shift)] +
                                                      cosine_table[static_cast <std::uint8_t>(row + y_shift)]);
            for (const std::size_t at : {cell, cell + 1, cell + width, cell + width + 1}) {
                pixels[at] = c;
            }
            cell += 2;
            column = static_cast <std::uint8_t>(column + 2);
        } while (column != 0);
        cell += width;
        row = static_cast <std::uint8_t>(row + 4);
    } while (row != 0);
}

} // namespace

std::unique_ptr <effect_base> make_mode_q_plasma() {
    return std::make_unique <mode_q_plasma>();
}

} // namespace demoscene
