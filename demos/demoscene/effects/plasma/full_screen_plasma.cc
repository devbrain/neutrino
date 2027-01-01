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
 * @brief A table plasma: each cell adds a sine, across the row and shifted by a sine of the row,
 *        to a cosine down the column, shifted by a sine that moves.
 *
 * Cell (x, y) of 80x57 takes c = (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255, the indices taken
 * mod 255 and the sum a byte. The first term is a wave across the row whose phase is itself a
 * sine of the row, so the rows bend against each other; the second is one cosine down the
 * screen, moved as a whole by S1[j]. Each retrace i falls by 1 and j rises by 2, so the bends
 * roll down a row a retrace and the bands swing up and down. The palette's two ramps, each up
 * and back down, blue then red, make the sum read as smooth colour; the mod 255 keeps c off
 * entry 255, which the palette leaves. The cells are four pixels by seven scanlines, the CRTC's
 * maximum scan line set to 6.
 *
 * Port notes: PLASMA1 by Bas van Gaalen (1995), as BIGSCREE (1994). The raster time it shows in
 * the border is not shown: the gallery's screen has no border.
 */
class full_screen_plasma final : public screen_effect {
public:
    full_screen_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255; i -= 1, j += 2 a retrace";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMA1: a sine table's row shifted by the sine table, added to a cosine table's column, "
               "over the whole screen in 80x57 cells of 4 pixels by 7 scanlines, in blue and red.";
    }

private:
    void frame() override;

    std::uint8_t m_x_phase = 50;
    std::uint8_t m_y_phase = 90;
};

full_screen_plasma::full_screen_plasma()
    : screen_effect(unchained_80x400, frame_start::keep) {
    screen().set_max_scan_line(6);
    set_mirrored_ramps(screen(), [](int x) { return dac_color(x / 4, x / 2, x); },
                       [](int x) { return dac_color(x, x / 4, x / 2); });
}

void full_screen_plasma::frame() {
    m_x_phase = static_cast <std::uint8_t>(m_x_phase - 1);
    m_y_phase = static_cast <std::uint8_t>(m_y_phase + 2);
    for (int y = 0; y <= 56; ++y) {
        const auto row = screen().row(y);
        const std::uint8_t x_shift = sine_table[static_cast <std::size_t>((y + m_x_phase) % 255)];
        const std::uint8_t y_shift = sine_table[static_cast <std::size_t>(m_y_phase % 255)];
        for (int x = 0; x < screen().width(); ++x) {
            // c is a byte: the sum wraps at 256 before the mod 255
            const auto c = static_cast <std::uint8_t>(sine_table[static_cast <std::size_t>((x + x_shift) % 255)] +
                                                      cosine_table[static_cast <std::size_t>((y + y_shift) % 255)]);
            row[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(c % 255);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_full_screen_plasma() {
    return std::make_unique <full_screen_plasma>();
}

} // namespace demoscene
