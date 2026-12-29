#include "scroll_text.hh"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace demoscene {

scroll_text::scroll_text(std::string_view text, last_character last)
    : m_text(text),
      m_end(last == last_character::hidden ? text.size() - 1 : text.size()) {
    if (text.empty() || m_end == 0) {
        throw std::invalid_argument("scroll_text: no character to show");
    }
}

unsigned char scroll_text::next() noexcept {
    const auto c = static_cast <unsigned char>(m_text[m_at]);
    if (++m_at == m_end) {
        m_at = 0;
    }
    return c;
}

glyph_cursor::glyph_cursor(int columns, int repeat)
    : m_steps(columns * repeat),
      m_repeat(repeat) {
    if (columns < 1 || repeat < 1) {
        throw std::invalid_argument("glyph_cursor: a glyph needs a column and a step a column");
    }
}

bool glyph_cursor::advance() noexcept {
    if (++m_step < m_steps) {
        return false;
    }
    m_step = 0;
    return true;
}

void feed_column(screen& target, int x, int top, const rom_glyphs& glyphs, unsigned char c, int column,
                 std::span <const std::uint8_t> colors) {
    if (colors.size() < static_cast <std::size_t>(glyphs.height())) {
        throw std::invalid_argument("feed_column: a colour for each of the glyph's rows is needed");
    }
    if (x < 0 || x >= target.width() || top < 0 || top + glyphs.height() > target.height()) {
        throw std::out_of_range("feed_column: a glyph's column at (" + std::to_string(x) + ", "
                                + std::to_string(top) + ") is not on the screen");
    }
    for (int y = 0; y < glyphs.height(); ++y) {
        const std::uint8_t shown = glyphs.lit(c, y, column) ? colors[static_cast <std::size_t>(y)] : std::uint8_t{0};
        target.row(top + y)[static_cast <std::size_t>(x)] = shown;
    }
}

void feed_cells(text_mode_canvas& target, int first_row, int rows_per_pixel, const rom_glyphs& glyphs,
                unsigned char c, int column, text_cell lit, text_cell unlit) {
    if (rows_per_pixel < 1) {
        throw std::invalid_argument("feed_cells: a pixel needs a row of cells");
    }
    // the first and the last row's cells in memory, before any is written
    static_cast <void>(target.cell(text_mode_canvas::columns - 1, first_row));
    static_cast <void>(target.cell(text_mode_canvas::columns - 1, first_row + glyphs.height() * rows_per_pixel - 1));
    for (int y = 0; y < glyphs.height(); ++y) {
        const text_cell shown = glyphs.lit(c, y, column) ? lit : unlit;
        for (int k = 0; k < rows_per_pixel; ++k) {
            target.cell(text_mode_canvas::columns - 1, first_row + y * rows_per_pixel + k) = shown;
        }
    }
}

} // namespace demoscene
