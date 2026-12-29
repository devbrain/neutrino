#include "text_scrolling.hh"
#include "../../screen/screen_effect.hh"
#include "scrollers.hh"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief SCR_HUGE by Bas van Gaalen (1994): the 8x16 ROM font blown up to 4x3 full-block cells
 *        a pixel, 48 rows tall, coarse scrolled a cell a retrace in 80x50.
 */
class huge_scroller final : public text_screen_effect {
public:
    huge_scroller() : text_screen_effect(text_mode::vga_80x50), m_rom(rom_font(text_mode::vga_80x25)) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_text = 0;             // the next character of the scroll text
    std::vector <std::uint8_t> m_rom;   // the 8x16 ROM font the text is read from
    int m_char = 0;                     // the character coming in
    int m_step = 0;                     // its retraces done
    int m_steps = 0;                    // the retraces it takes
};

constexpr std::string_view huge_text = "Large and bright enough?   ";

void huge_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text = 0;
    m_char = 0;
    m_step = 0;
    m_steps = 0;
    // SCR_HUGE copies a screen cleared to zeros over memory every retrace: the cursor, left at
    // address 0, lights black there, or green on a green block.
    screen.clear(text_cell{0, 0x00});
}

void huge_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void huge_scroller::frame() {
    // Each of the 8 font columns stays 4 retraces: a font pixel is 4x3 cells.
    if (m_step == m_steps) {
        m_char = next_char(huge_text, m_text);
        m_step = 0;
        m_steps = 8 * 4;
    }
    const int bit = 7 - m_step / 4;
    for (int row = 0; row < 48; ++row) {
        shift_left(screen(), row, 1);
    }
    for (int y = 0; y < 16; ++y) {
        const bool lit = (m_rom[static_cast <std::size_t>(m_char * 16 + y)] >> bit) & 1;
        for (int y2 = 0; y2 < 3; ++y2) {
            screen().cell(text_mode_canvas::columns - 1, y * 3 + y2) =
                lit ? text_cell{0xDB, 0x0A} : text_cell{' ', 0x00};
        }
    }
    ++m_step;
}

std::string_view huge_scroller::math_formula() const noexcept {
    return "cell(79, 3y+j) = rom16[c][y] bit (7 - i/4) ? 219 : 32";
}

std::string_view huge_scroller::description() const noexcept {
    return "SCR_HUGE: the 8x16 ROM font blown up to 4x3 full-block cells a pixel, 48 rows tall, "
           "coarse scrolled a cell a retrace in 80x50.";
}

} // namespace

std::unique_ptr <effect_base> make_huge_scroller() {
    return std::make_unique <huge_scroller>();
}

} // namespace demoscene
