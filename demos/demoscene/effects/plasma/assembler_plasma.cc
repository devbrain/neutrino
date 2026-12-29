#include "plasmas.hh"
#include "table_plasma.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>
#include <cstddef>

namespace demoscene {

namespace {

using table_plasma::stab1;
using table_plasma::stab2;

/**
 * @brief PLASMA2 by Bas van Gaalen (1994): the table plasma in assembler, in a window of 70x150
 *        cells four pixels by two scanlines, rows 25 to 174 of the screen's 200.
 *
 * Its assembler differs from the Pascal it keeps in a comment twice: it shifts the cosine column
 * by S2[j], not S1[j], and draws rows 25 to 174, not 10 to 189. Its sums wrap at 256 with no
 * mod 255, as that Pascal's do, so c reaches entry 255, which the program leaves the BIOS's
 * black. The raster time it shows in the border is not shown: the gallery's screen has no border.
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

    std::uint8_t m_i1 = 0;
    std::uint8_t m_j1 = 90;
};

assembler_plasma::assembler_plasma()
    : screen_effect(unchained_80x400, frame_start::keep) {
    screen().set_max_scan_line(1);
    for (int x = 0; x <= 63; ++x) {
        screen().set_palette_color(x, dac_color(x / 4, x / 2, x / 2));
        screen().set_palette_color(127 - x, dac_color(x / 4, x / 2, x / 2));
        screen().set_palette_color(127 + x, dac_color(x, x / 4, x / 2));
        screen().set_palette_color(254 - x, dac_color(x, x / 4, x / 2));
    }
}

void assembler_plasma::frame() {
    m_i1 = static_cast <std::uint8_t>(m_i1 + 255);
    m_j1 = static_cast <std::uint8_t>(m_j1 + 1);
    for (int y = 25; y < 175; ++y) {
        const auto row = screen().row(y);
        const std::uint8_t dl = stab1[static_cast <std::size_t>((y + m_i1) & 0xff)];
        const std::uint8_t dh = stab2[m_j1];
        for (int x = 5; x < 75; ++x) {
            row[static_cast <std::size_t>(x)] =
                static_cast <std::uint8_t>(stab1[static_cast <std::size_t>((x + dl) & 0xff)] +
                                           stab2[static_cast <std::size_t>((y + dh) & 0xff)]);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_assembler_plasma() {
    return std::make_unique <assembler_plasma>();
}

} // namespace demoscene
