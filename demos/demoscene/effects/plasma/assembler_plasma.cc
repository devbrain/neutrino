#include "plasmas.hh"
#include "table_plasma.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

using table_plasma::sine_table;
using table_plasma::cosine_table;

/**
 * @brief A table plasma in assembler: a sine across each row, shifted by a sine of the row,
 *        added to a cosine down the column, shifted by a cosine that moves.
 *
 * Cell (x, y) takes c = S1[x + S1[y + i]] + S2[y + S2[j]], every index and the sum a byte, so
 * they all wrap at 256, for columns 5 to 74 and rows 25 to 174 of the screen's 200. Each retrace
 * i falls by 1 and j rises by 1. The palette is two ramps, each up and back down, teal then pink.
 * The cells are four pixels by two scanlines, the CRTC's maximum scan line set to 1.
 *
 * Port notes: PLASMA2 by Bas van Gaalen (1994). Its assembler differs from the Pascal it keeps in
 * a comment twice: it shifts the cosine column by S2[j], not S1[j], and draws rows 25 to 174,
 * not 10 to 189. Its sums wrap at 256 with no mod 255, as that Pascal's do, so c reaches entry
 * 255, which the program leaves the BIOS's black. The raster time it shows in the border is not
 * shown: the gallery's screen has no border.
 */
class assembler_plasma final : public screen_effect {
public:
    assembler_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = (S1[x + S1[y + i]] + S2[y + S2[j]]) mod 256; i -= 1, j += 1 a retrace";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMA2: the plasma in assembler, which shifts the cosine column by S2[j], not S1[j], "
               "in a window of 70x150 cells of 4 pixels by 2 scanlines.";
    }

private:
    void frame() override;

    std::uint8_t m_x_phase = 0;
    std::uint8_t m_y_phase = 90;
};

assembler_plasma::assembler_plasma()
    : screen_effect(unchained_80x400, frame_start::keep) {
    screen().set_max_scan_line(1);
    set_mirrored_ramps(screen(), [](int x) { return dac_color(x / 4, x / 2, x / 2); },
                       [](int x) { return dac_color(x, x / 4, x / 2); });
}

void assembler_plasma::frame() {
    m_x_phase = static_cast <std::uint8_t>(m_x_phase + 255);
    m_y_phase = static_cast <std::uint8_t>(m_y_phase + 1);
    for (int y = 25; y < 175; ++y) {
        const auto row = screen().row(y);
        const std::uint8_t x_shift = sine_table[static_cast <std::size_t>((y + m_x_phase) & 0xff)];
        const std::uint8_t y_shift = cosine_table[m_y_phase];
        for (int x = 5; x < 75; ++x) {
            row[static_cast <std::size_t>(x)] =
                static_cast <std::uint8_t>(sine_table[static_cast <std::size_t>((x + x_shift) & 0xff)] +
                                           cosine_table[static_cast <std::size_t>((y + y_shift) & 0xff)]);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_assembler_plasma() {
    return std::make_unique <assembler_plasma>();
}

} // namespace demoscene
