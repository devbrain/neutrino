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
 * @brief PLASMA1 by Bas van Gaalen (1995), as BIGSCREE (1994): the table plasma over the whole
 *        Mode X screen, 80x57 cells four pixels by seven scanlines.
 *
 * It sets the CRTC's maximum scan line to 6. The raster time it shows in the border is not
 * shown: the gallery's screen has no border.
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

    std::uint8_t m_i1 = 50;
    std::uint8_t m_j1 = 90;
};

full_screen_plasma::full_screen_plasma()
    : screen_effect(unchained_80x400, frame_start::keep) {
    screen().set_max_scan_line(6);
    for (int x = 0; x <= 63; ++x) {
        screen().set_palette_color(x, dac_color(x / 4, x / 2, x));
        screen().set_palette_color(127 - x, dac_color(x / 4, x / 2, x));
        screen().set_palette_color(127 + x, dac_color(x, x / 4, x / 2));
        screen().set_palette_color(254 - x, dac_color(x, x / 4, x / 2));
    }
}

void full_screen_plasma::frame() {
    m_i1 = static_cast <std::uint8_t>(m_i1 - 1);
    m_j1 = static_cast <std::uint8_t>(m_j1 + 2);
    for (int y = 0; y <= 56; ++y) {
        const auto row = screen().row(y);
        const std::uint8_t i2 = stab1[static_cast <std::size_t>((y + m_i1) % 255)];
        const std::uint8_t j2 = stab1[static_cast <std::size_t>(m_j1 % 255)];
        for (int x = 0; x <= 79; ++x) {
            // c is a byte: the sum wraps at 256 before the mod 255
            const auto c = static_cast <std::uint8_t>(stab1[static_cast <std::size_t>((x + i2) % 255)] +
                                                       stab2[static_cast <std::size_t>((y + j2) % 255)]);
            row[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(c % 255);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_full_screen_plasma() {
    return std::make_unique <full_screen_plasma>();
}

} // namespace demoscene
