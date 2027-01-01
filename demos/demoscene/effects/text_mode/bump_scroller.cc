#include "scrollers.hh"
#include "../../geometry/sine_table.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

constexpr std::string_view bump_text = "Another way to scroll... :-)     ";

/**
 * @brief A pixel-smooth sine scroller in text mode: each font pixel a two-pixel dash, in one of
 *        eight characters redefined so the dash sits on any of a cell's eight rows.
 *
 * Characters 128 to 135 are redefined, 128 + r a dash on glyph row r, and the 80x50 screen's cells
 * are 8 scanlines tall. The 8x8 font's pixels move a column to the left each retrace through a
 * bitmap of 80 columns of 8, the incoming glyph column at the right. Each retrace the cells the
 * bitmap was placed in the retrace before are wiped to spaces, and every lit pixel (x, y) is drawn
 * at row y + s div 8 as character 128 + s mod 8, s = 250 + 75·sin over two turns of 255 entries,
 * taken at column x plus the phase, which steps back by one each retrace. Only characters are
 * written, so the dashes keep the white the screen was cleared to.
 *
 * Port notes: SCRBUMP by Bas van Gaalen ("another way to scroll"). Its phase is a byte that
 * Pascal's signed mod takes from 0 to -1, so to 255, which is 0 again round 255: the sine stands
 * still a retrace each lap. R starts it again.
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
    static constexpr int sine_length = 255;

    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    scroll_text m_text{bump_text};
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    std::array <int, 256> m_heights{};
    std::array <std::array <int, 8>, text_mode_canvas::columns> m_drawn_cells{};     // where each dot was drawn
    std::array <std::array <std::uint8_t, 8>, text_mode_canvas::columns> m_bitmap{};
    unsigned char m_char = 0;                       // the character coming in
    glyph_cursor m_column;                          // its column coming in
    std::uint8_t m_phase = 0;
};

bump_scroller::bump_scroller() : text_screen_effect(text_mode::vga_80x50) {
    fill_sine_table(m_heights, {.amplitude = 75, .offset = 250, .turns = 2, .period = sine_length});
    start();
}

void bump_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    screen.clear(text_cell{' ', 0x0F});
    screen.write(0, 1, "In case you don't believe it: this is textmode...", 0x0F);
    // the cursor back at the top left, its cell black on black
    screen.set_cursor_location(0);
    screen.cell(0, 0).attribute = 0;
    define_row_glyphs(screen, 128, 3);
    for (auto& column : m_drawn_cells) {
        column.fill(0);
    }
    for (auto& column : m_bitmap) {
        column.fill(0);
    }
    m_char = m_text.next();
    m_column.restart();
    m_phase = 0;
}

void bump_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void bump_scroller::frame() {
    scroll_left(m_bitmap, 1);
    for (std::size_t font_row = 0; font_row < 8; ++font_row) {
        m_bitmap.back()[font_row] = m_font.lit(m_char, static_cast <int>(font_row), m_column.column()) ? 1 : 0;
    }
    if (m_column.advance()) {
        m_char = m_text.next();
    }
    const std::span <text_cell> memory = screen().memory();
    for (const auto& column : m_drawn_cells) {
        for (const int at : column) {
            memory[static_cast <std::size_t>(at)].character = ' ';
        }
    }
    for (std::size_t x = 0; x < m_bitmap.size(); ++x) {
        const int height = m_heights[(m_phase + x) % sine_length];
        for (std::size_t y = 0; y < 8; ++y) {
            m_drawn_cells[x][y] =
                (static_cast <int>(y) + height / 8) * text_mode_canvas::columns + static_cast <int>(x);
            if (m_bitmap[x][y] == 1) {
                memory[static_cast <std::size_t>(m_drawn_cells[x][y])].character =
                    static_cast <std::uint8_t>(128 + height % 8);
            }
        }
    }
    // sspd = -1: Pascal's mod keeps the sign, so 0 goes to -1, which the byte holds as 255
    m_phase = static_cast <std::uint8_t>((m_phase - 1) % sine_length);
}

} // namespace

std::unique_ptr <effect_base> make_bump_scroller() {
    return std::make_unique <bump_scroller>();
}

} // namespace demoscene
