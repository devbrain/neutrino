#include "plasmas.hh"
#include "table_plasma.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A table plasma in a window: a sine across each row, shifted by a sine of the row, added
 *        to a cosine down the column, shifted by a sine that moves.
 *
 * Cell (x, y) takes c = (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255, the indices taken mod 255
 * and the sum a byte, for columns 5 to 74 and rows 20 to 50 of the screen's 80. Each retrace i
 * falls by 1 and j rises by 1, so the rows' bends roll down and the bands swing slowly. The
 * palette is two ramps, each up and back down, teal then pink. The cells are four pixels by five
 * scanlines: the program sets mode 13h, unchains it, and sets the CRTC's maximum scan line to 4.
 *
 * Port notes: PLASMA by Bas van Gaalen (1994). The raster time it shows in the border is not
 * shown: the gallery's screen has no border.
 */
class window_plasma final : public screen_effect {
public:
    window_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255; i -= 1, j += 1 a retrace";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMA: the same tables in a window of 70x31 cells of 4 pixels by 5 scanlines, j stepping "
               "1 a retrace, in teal and pink.";
    }

private:
    void frame() override;

    std::uint8_t m_x_phase = 50;
    std::uint8_t m_y_phase = 90;
};

window_plasma::window_plasma()
    : screen_effect(unchained_80x400, frame_start::keep) {
    screen().set_max_scan_line(4);
    set_mirrored_ramps(screen(), [](int x) { return dac_color(x / 4, x / 2, x / 2); },
                       [](int x) { return dac_color(x, x / 4, x / 2); });
}

void window_plasma::frame() {
    m_x_phase = static_cast <std::uint8_t>(m_x_phase - 1);
    m_y_phase = static_cast <std::uint8_t>(m_y_phase + 1);
    table_plasma::draw_table_plasma(screen(), {5, 20, 70, 31}, m_x_phase, m_y_phase);
}

} // namespace

std::unique_ptr <effect_base> make_window_plasma() {
    return std::make_unique <window_plasma>();
}

} // namespace demoscene
