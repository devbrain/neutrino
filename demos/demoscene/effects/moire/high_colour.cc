#include "moires.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

constexpr int cell_rows = 133;              // the program's rows, a scanline of each colour each
constexpr int cell_columns = 80;

/**
 * @brief Colour from three ramps: rings in red, green and blue on scanlines that take turns, which
 *        the eye mixes.
 *
 * Mode 13h unchained, a byte lighting four pixels and each row on one scanline, is 80 cells by
 * 400. The palette holds three ramps: 0 to 63 black to red, 64 to 127 black to green, 128 to 191
 * black to blue. Each pass works out 133 rows of rings three times, once about each centre
 * (x_k, y_k), with no multiply per cell: along a row a sum that starts at (y - y_k)² + x_k² gains
 * 2·(x - x_k) at each cell, the squared distance less x + 1, and the cell takes
 * sini[(sum shr 3) and 255], a sine table of 1 to 63. Row y's red goes on scanline 3y, its green
 * (plus 64) on 3y + 1 and its blue (plus 128) on 3y + 2, so each three scanlines mix into one
 * colour; scanline 399 stays black. Then the pass counter ctr rises, and with t = 10·ctr the
 * centres move along the same table: x_1 = sini[t div 12], x_2 = sini[t div 11], x_3 = sini[ctr],
 * y_1 = sini[t shr 3 + 64], y_2 = sini[t div 7 + 64] and y_3 = sini[t div 12 + 64].
 *
 * Port notes: HICOL2 by Daniel Vollmer (Fusion). The sums and t are 16 bits and the table's
 * indices bytes, which wrap; the first pass draws every centre at 0. The program drew into a
 * buffer it then copied to the screen; here the rows go on the screen, as the copy left them.
 */
class high_colour final : public screen_effect {
public:
    high_colour();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c_k = S[((x + 1 - x_k)² + (y - y_k)² - x - 1) / 8 mod 256], S[i] = 32 + 31·sin(iπ/128); "
               "red, green, blue on scanlines 3y, 3y + 1, 3y + 2";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "HICOL2: three sets of rings in red, green and blue on scanlines that take turns, mixing into "
               "colour as their centres wander.";
    }

private:
    void frame() override;

    std::array <std::int16_t, 256> m_sines{};   // sini: Round(Sin(i·π/128)·31) + 32, from 1 to 63
    std::array <std::int16_t, 3> m_centres_x{}; // the centres, x_1 to x_3
    std::array <std::int16_t, 3> m_centres_y{}; // and y_1 to y_3
    std::uint16_t m_passes = 0;                 // ctr, the passes drawn
};

high_colour::high_colour()
    : screen_effect(unchained_80x400) {
    fill_sine_table(m_sines, {.amplitude = 31, .offset = 32});
    screen().set_max_scan_line(0);
    for (int c = 0; c < 64; ++c) {
        screen().set_palette_color(c, dac_color(c, 0, 0));
        screen().set_palette_color(c + 64, dac_color(0, c, 0));
        screen().set_palette_color(c + 128, dac_color(0, 0, c));
    }
}

void high_colour::frame() {
    for (int y = 0; y < cell_rows; ++y) {
        for (std::size_t k = 0; k < 3; ++k) {
            const auto row = screen().row(3 * y + static_cast <int>(k));
            const int dy = y - m_centres_y[k];
            auto sum = static_cast <std::int16_t>(dy * dy + m_centres_x[k] * m_centres_x[k]);
            for (int x = 0; x < cell_columns; ++x) {
                sum = static_cast <std::int16_t>(sum + 2 * (x - m_centres_x[k]));
                const auto index = static_cast <std::size_t>(static_cast <std::uint16_t>(sum) >> 3 & 0xff);
                row[static_cast <std::size_t>(x)] =
                    static_cast <std::uint8_t>(m_sines[index] + 64 * static_cast <int>(k));
            }
        }
    }
    m_passes = static_cast <std::uint16_t>(m_passes + 1);
    const auto t = static_cast <std::uint16_t>(m_passes * 10);
    const auto sine = [this](int i) { return m_sines[static_cast <std::size_t>(i & 0xff)]; };
    m_centres_x = {sine(t / 12), sine(t / 11), sine(m_passes)};
    m_centres_y = {sine((t >> 3) + 64), sine(t / 7 + 64), sine(t / 12 + 64)};
}

} // namespace

std::unique_ptr <effect_base> make_high_colour() {
    return std::make_unique <high_colour>();
}

} // namespace demoscene
