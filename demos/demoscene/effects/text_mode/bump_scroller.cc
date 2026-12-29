#include "text_scrolling.hh"
#include "../../screen/screen_effect.hh"
#include "scrollers.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>
#include <algorithm>
#include <span>

namespace demoscene {

namespace {

/**
 * @brief SCRBUMP by Bas van Gaalen ("another way to scroll"): a sine scroll in 80x50 text mode,
 *        each pixel of the 8x8 font a dash two pixels wide in a character of its own, one of
 *        eight redefined so that the dash sits on any of a cell's eight rows.
 *
 * Characters 128 to 135 are redefined, 128 + r a dash on glyph row r. The font's 8 rows of 80
 * columns move a column to the left each retrace, the incoming one at the right; each retrace
 * the last frame's dots are wiped and every set pixel drawn at row y + s div 8 in character 128 +
 * s mod 8, s the sine of its column, whose phase steps back by one each retrace, round 255. The
 * phase is a byte that Pascal's mod, signed, takes from 0 to -1, so to 255, which is 0 again
 * round 255: the sine stands still a retrace each lap. Only characters are written, so the dots
 * keep clrscr's white. Where a font pixel is clear the program zeroes a stale cell of its bitmap
 * instead, leaving the incoming one what the shift brought in past the array's end, never 1:
 * here it is 0, which draws the same nothing. The program ran until a key; R starts it again.
 */
class bump_scroller final : public text_screen_effect {
public:
    bump_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "s = round(75·sin(4πi / 255)) + 250; dot at row y + s div 8 in char 128 + s mod 8";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCRBUMP: a sine scroll in text mode, each font pixel a two-pixel dash in one of eight redefined "
               "characters.";
    }

private:
    static constexpr int slen = 255;

    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_text = 0;                         // the next character of the scroll text
    std::vector <std::uint8_t> m_rom;               // the 8x8 ROM font the text is read from
    std::array <int, 256> m_stab{};
    std::array <std::array <int, 8>, 80> m_postab{};    // where each dot was drawn
    std::array <std::array <std::uint8_t, 8>, 80> m_bitmap{};
    int m_char = 0;                                 // the character coming in
    int m_column = 8;                               // its columns done
    std::uint8_t m_sctr = 0;
};

constexpr std::string_view bump_text = "Another way to scroll... :-)     ";

bump_scroller::bump_scroller() : text_screen_effect(text_mode::vga_80x50),
      m_rom(rom_font(text_mode::vga_80x50)) {
    for (std::size_t i = 0; i < m_stab.size(); ++i) {
        // Pascal's round: halves away from 0
        const double s = std::sin(4 * std::numbers::pi * static_cast <double>(i) / slen);
        m_stab[i] = static_cast <int>(std::lround(s * 75)) + 250;
    }
    start();
}

void bump_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text = 0;
    screen.clear(text_cell{' ', 0x0F});
    screen.write(0, 1, "In case you don't believe it: this is textmode...", 0x0F);
    // the cursor back at the top left, its cell black on black
    screen.set_cursor_location(0);
    screen.cell(0, 0).attribute = 0;
    for (int i = 0; i < 8; ++i) {
        std::array <std::uint8_t, 8> charset{};
        charset[static_cast <std::size_t>(i)] = 3;
        screen.set_glyph(static_cast <std::uint8_t>(128 + i), charset);
    }
    for (auto& column : m_postab) {
        column.fill(0);
    }
    for (auto& column : m_bitmap) {
        column.fill(0);
    }
    m_column = 8;
    m_sctr = 0;
}

void bump_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void bump_scroller::frame() {
    if (m_column == 8) {
        m_char = next_char(bump_text, m_text);
        m_column = 0;
    }
    std::copy(m_bitmap.begin() + 1, m_bitmap.end(), m_bitmap.begin());
    for (std::size_t l = 0; l < 8; ++l) {
        const bool lit = (m_rom[static_cast <std::size_t>(m_char * 8) + l] << m_column) & 0x80;
        m_bitmap[79][l] = lit ? 1 : 0;
    }
    ++m_column;
    const std::span <text_cell> memory = screen().memory();
    for (const auto& column : m_postab) {
        for (const int at : column) {
            memory[static_cast <std::size_t>(at)].character = ' ';
        }
    }
    for (std::size_t x = 0; x < 80; ++x) {
        const int s = m_stab[(m_sctr + x) % slen];
        for (std::size_t y = 0; y < 8; ++y) {
            m_postab[x][y] = (static_cast <int>(y) + s / 8) * text_mode_canvas::columns + static_cast <int>(x);
            if (m_bitmap[x][y] == 1) {
                memory[static_cast <std::size_t>(m_postab[x][y])].character = static_cast <std::uint8_t>(128 + s % 8);
            }
        }
    }
    // sspd = -1: Pascal's mod keeps the sign, so 0 goes to -1, which the byte holds as 255
    m_sctr = static_cast <std::uint8_t>((m_sctr - 1) % slen);
}

} // namespace

std::unique_ptr <effect_base> make_bump_scroller() {
    return std::make_unique <bump_scroller>();
}

} // namespace demoscene
