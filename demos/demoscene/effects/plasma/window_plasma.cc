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
 * @brief PLASMA by Bas van Gaalen (1994): the table plasma in a window of 70x31 cells four
 *        pixels by five scanlines, rows 20 to 50 of the screen's 80.
 *
 * It sets mode 13h, unchains it, and sets the CRTC's maximum scan line to 4. The raster time it
 * shows in the border is not shown: the gallery's screen has no border.
 */
class window_plasma final : public screen_effect {
public:
    window_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255; i -= 1, j += 1 a retrace";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMA: the same tables in a window of 70x31 cells of 4 pixels by 5 scanlines, j stepping "
               "1 a retrace, in teal and red.";
    }

private:
    void frame() override;

    std::uint8_t m_i1 = 50;
    std::uint8_t m_j1 = 90;
};

window_plasma::window_plasma()
    : screen_effect(unchained_80x400, frame_start::keep) {
    screen().set_max_scan_line(4);
    for (int x = 0; x <= 63; ++x) {
        screen().set_palette_color(x, dac_color(x / 4, x / 2, x / 2));
        screen().set_palette_color(127 - x, dac_color(x / 4, x / 2, x / 2));
        screen().set_palette_color(127 + x, dac_color(x, x / 4, x / 2));
        screen().set_palette_color(254 - x, dac_color(x, x / 4, x / 2));
    }
}

void window_plasma::frame() {
    m_i1 = static_cast <std::uint8_t>(m_i1 - 1);
    m_j1 = static_cast <std::uint8_t>(m_j1 + 1);
    for (int y = 20; y <= 50; ++y) {
        const auto row = screen().row(y);
        const std::uint8_t i2 = stab1[static_cast <std::size_t>((y + m_i1) % 255)];
        const std::uint8_t j2 = stab1[static_cast <std::size_t>(m_j1 % 255)];
        for (int x = 5; x <= 74; ++x) {
            // c is a byte: the sum wraps at 256 before the mod 255
            const auto c = static_cast <std::uint8_t>(stab1[static_cast <std::size_t>((x + i2) % 255)] +
                                                       stab2[static_cast <std::size_t>((y + j2) % 255)]);
            row[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(c % 255);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_window_plasma() {
    return std::make_unique <window_plasma>();
}

} // namespace demoscene
