#include "text_scrolling.hh"
#include "../../screen/screen_effect.hh"
#include "scrollers.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string_view>
#include <vector>
#include <cstddef>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief SCR_TXT1 by Bas van Gaalen (1994): characters 128-135 redefined as dashes on glyph
 *        rows 0-7, so a sine places every font pixel on its exact scanline -- a pixel-smooth
 *        sine scroll in 80x50 text mode. The cursor blinks after the caption.
 */
class glyph_sine_scroller final : public text_screen_effect {
public:
    glyph_sine_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_text = 0;                     // the next character of the scroll text
    std::vector <std::uint8_t> m_rom;           // the 8x8 ROM font the text is read from
    std::array <int, 255> m_sine{};             // the scanline of each phase
    int m_char = 0;                             // the character coming in
    int m_step = 0;                             // its columns done
    int m_steps = 0;                            // the columns it takes
    int m_phase = 0;                            // the sine's phase
    std::array <std::array <bool, 8>, 80> m_bitmap{};  // the font pixels on screen
    std::vector <int> m_dashes;                 // the cells holding a dash
};

constexpr std::string_view glyph_sine_text = "Another way to scroll... :-)     ";

glyph_sine_scroller::glyph_sine_scroller()
    : text_screen_effect(text_mode::vga_80x50),
      m_rom(rom_font(text_mode::vga_80x50)) {
    for (std::size_t i = 0; i < m_sine.size(); ++i) {
        const double a = 4.0 * std::numbers::pi * static_cast <double>(i) / 255.0;
        m_sine[i] = static_cast <int>(std::lround(std::sin(a) * 75.0)) + 250;
    }
    start();
}

void glyph_sine_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text = 0;
    m_char = 0;
    m_step = 0;
    m_steps = 0;
    m_phase = 0;
    m_bitmap = {};
    m_dashes.clear();
    screen.write(1, 0, "In case you don't believe it: this is textmode...", 0x0F);
    screen.set_cursor_location(50);    // right after the caption, blinking
    // Character 128 + i: a three-pixel dash on glyph row i.
    for (int i = 0; i < 8; ++i) {
        std::array <std::uint8_t, 8> rows{};
        rows[static_cast <std::size_t>(i)] = 0x07;
        screen.set_glyph(static_cast <std::uint8_t>(128 + i), rows);
    }
}

void glyph_sine_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void glyph_sine_scroller::frame() {
    if (m_step == m_steps) {
        m_char = next_char(glyph_sine_text, m_text);
        m_step = 0;
        m_steps = 8;
    }
    // The font pixels move a column left; the character's next column comes in.
    std::copy(m_bitmap.begin() + 1, m_bitmap.end(), m_bitmap.begin());
    for (int l = 0; l < 8; ++l) {
        const std::uint8_t row = m_rom[static_cast <std::size_t>(m_char * 8 + l)];
        m_bitmap[79][static_cast <std::size_t>(l)] = ((row << m_step) & 0x80) != 0;
    }
    text_mode_canvas& s = screen();
    for (const int address : m_dashes) {
        s.memory()[static_cast <std::size_t>(address)].character = ' ';
    }
    m_dashes.clear();
    // A font pixel at column x, row y lands on scanline sine + 8y: cell row (sine / 8 + y), the
    // dash on glyph row sine mod 8.
    for (int x = 0; x < text_mode_canvas::columns; ++x) {
        const int scanline = m_sine[static_cast <std::size_t>((m_phase + x) % 255)];
        for (int y = 0; y < 8; ++y) {
            if (m_bitmap[static_cast <std::size_t>(x)][static_cast <std::size_t>(y)]) {
                const int row = y + scanline / 8;
                s.cell(x, row).character = static_cast <std::uint8_t>(128 + scanline % 8);
                m_dashes.push_back(row * text_mode_canvas::columns + x);
            }
        }
    }
    m_phase = (m_phase + 254) % 255;
    ++m_step;
}

std::string_view glyph_sine_scroller::math_formula() const noexcept {
    return "s(x) = 250 + 75·sin(4π(x - t)/255); cell(x, y + s/8) = 128 + s mod 8";
}

std::string_view glyph_sine_scroller::description() const noexcept {
    return "SCR_TXT1: characters 128-135 redefined as dashes on glyph rows 0-7 put each font pixel on its "
           "exact scanline: a pixel-smooth sine scroll in text mode.";
}

} // namespace

std::unique_ptr <effect_base> make_glyph_sine_scroller() {
    return std::make_unique <glyph_sine_scroller>();
}

} // namespace demoscene
