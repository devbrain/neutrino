#include "text_scrolling.hh"
#include "../../screen/screen_effect.hh"
#include "scrollers.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief BIGSCROL by Bas van Gaalen (1994): the 8x16 ROM font blown up to 5x3 grey full-block
 *        cells a pixel, 48 rows tall, coarse scrolled a cell a retrace in 80x50.
 *
 * Each retrace the program moves the 48 rows of its own screen a cell to the left, writes the
 * incoming font column into the last one, and copies that screen over the shown one. A font
 * column stays five retraces, so a pixel is five cells wide and three tall. The copy covers the
 * screen's last two rows with its zeros too, and the cursor, left at the top left, is black on
 * black or grey on a grey block, unseen. The program ran until a key; R starts it again.
 */
class big_scroller final : public text_screen_effect {
public:
    big_scroller() : text_screen_effect(text_mode::vga_80x50), m_rom(rom_font(text_mode::vga_80x25)) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "cell(79, 3y+j) = rom16[c][y] bit x ? 219 : 32, each font column 5 retraces";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "BIGSCROL: the 8x16 ROM font blown up to 5x3 grey block cells a pixel, a cell a retrace in 80x50.";
    }

private:
    static constexpr int ys = 3;        // rows a font pixel is tall
    static constexpr int xs = 5;        // retraces, and so cells, a font column stays

    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_text = 0;             // the next character of the scroll text
    std::vector <std::uint8_t> m_rom;   // the 8x16 ROM font the text is read from
    int m_char = 0;                     // the character coming in
    int m_step = 0;                     // its retraces done
};

constexpr std::string_view big_text = " Large enough?   ";

void big_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text = 0;
    screen.clear(text_cell{0, 0x00});
    m_step = 8 * xs;
}

void big_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void big_scroller::frame() {
    if (m_step == 8 * xs) {
        m_char = next_char(big_text, m_text);
        m_step = 0;
    }
    const int bit = 7 - m_step / xs;
    for (int row = 0; row < 16 * ys; ++row) {
        shift_left(screen(), row, 1);
    }
    for (int y = 0; y < 16; ++y) {
        const bool lit = (m_rom[static_cast <std::size_t>(m_char * 16 + y)] >> bit) & 1;
        for (int y2 = 0; y2 < ys; ++y2) {
            // memw 2011 or 32: the block in grey, or a space in black
            screen().cell(text_mode_canvas::columns - 1, y * ys + y2) =
                lit ? text_cell{0xDB, 0x07} : text_cell{' ', 0x00};
        }
    }
    ++m_step;
}

} // namespace

std::unique_ptr <effect_base> make_big_scroller() {
    return std::make_unique <big_scroller>();
}

} // namespace demoscene
