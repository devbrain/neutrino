#include "moires.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/keys.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

constexpr int columns = 320;
constexpr int plate_rows = 400;             // each plate's rows, the display's scanlines
constexpr int row_addresses = columns / 4;  // a row's CRTC addresses, four pixels each
constexpr int steps = 100;                  // the passes of the program's loop, a turn

/**
 * @brief Zone plates moved by the VGA alone: two pictures drawn once, then shown through a
 *        moving start address and a moving split screen.
 *
 * Mode 13h unchained, a row a scanline, shows 320x400 pixels and has memory for 800 rows. Rows
 * 400 to 799 hold circles, 128 + (x² + y²) mod 128 with y counted from row 400, and rows 0 to
 * 399 hyperbolas, (x² − y²) mod 128: as the squares grow faster away from the corner, their
 * bands crowd into the fringes of a zone plate. Nothing is drawn after that. For y from 0 to 99,
 * over and over, each retrace sets the start address to row 400 + 80 + round(80·cos(πy/50)), so
 * the display slides over the circles, and the line compare to 20 + 4·(30 + round(30·sin(πy/50))):
 * below that scanline the VGA shows memory from its first row on, so the hyperbolas rise and fall
 * under the circles.
 *
 * Port notes: MODEX by Bas van Gaalen ("First mode-x routines", 1994). The plates' values are
 * 16-bit words that wrap, which mod 128 does not see; in the palette 128 shows as 0 and 127 as
 * 63, as the DAC keeps a value's low 6 bits. The VGA latches the start address as a retrace
 * begins and the program set it as the retrace ended, so a picture starts where the pass before
 * set it and its split where this pass set it; the first starts at 0. The program set the sync
 * polarities of 350 lines, so a monitor stretched its 400 lines past the screen's edges; here all
 * 400 show. Its drawing, which showed as it went, is done before the first picture here. Enter
 * ends it after the turn of 100 passes it is in, as a key did, and it starts again.
 */
class zone_plates final : public screen_effect {
public:
    zone_plates();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = (x² − y²) mod 128 under the split, 128 + (x² + y²) mod 128 over it; "
               "start row 400 + 80 + round(80·cos(πt/50)), split after scanline 140 + 4·round(30·sin(πt/50))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "MODEX: two zone plates, x² + y² and x² − y² mod 128, the display sliding over the circles while a "
               "split screen of the hyperbolas rises and falls under them.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::array <int, steps> m_rows{};       // Round(Cos(πy/50)·80) + 80
    std::array <int, steps> m_splits{};     // Round(Sin(πy/50)·30) + 30
    int m_step = 0;                         // y, the loop's pass
    int m_address = 0;                      // the start address the last pass set, latched next
    bool m_ending = false;                  // Enter pressed: it ends after this turn
};

zone_plates::zone_plates()
    : screen_effect(unchained_320x800) {
    fill_sine_table(m_rows, {.amplitude = 80, .offset = 80, .shape = wave::cosine});
    fill_sine_table(m_splits, {.amplitude = 30, .offset = 30});
    screen().set_max_scan_line(0);
    for (int i = 1; i <= 127; ++i) {
        screen().set_palette_color(127 + i, dac_color(128 - i / 2, 128 - i / 2, 10));
    }
    for (int i = 1; i <= 128; ++i) {
        screen().set_palette_color(i, dac_color(128 - i / 3, 128 - i / 2, 30));
    }
    for (int y = 0; y < plate_rows; ++y) {
        const auto hyperbolas = screen().row(y);
        const auto circles = screen().row(plate_rows + y);
        for (int x = 0; x < columns; ++x) {
            const auto i = static_cast <std::size_t>(x);
            circles[i] = static_cast <std::uint8_t>(128 + static_cast <std::uint16_t>(x * x + y * y) % 128);
            hyperbolas[i] = static_cast <std::uint8_t>(static_cast <std::uint16_t>(x * x - y * y) % 128);
        }
    }
}

void zone_plates::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        m_ending = true;
    }
}

void zone_plates::frame() {
    const auto y = static_cast <std::size_t>(m_step);
    screen().set_start_address(4 * m_address);
    screen().set_line_compare(20 + 4 * m_splits[y]);
    m_address = (plate_rows + m_rows[y]) * row_addresses;
    m_step = (m_step + 1) % steps;
    if (m_step == 0 && m_ending) {
        // It starts again: the mode's start address, the drawing done
        m_address = 0;
        m_ending = false;
    }
}

} // namespace

std::unique_ptr <effect_base> make_zone_plates() {
    return std::make_unique <zone_plates>();
}

} // namespace demoscene
