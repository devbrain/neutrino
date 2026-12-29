#pragma once

#include "rom_glyphs.hh"
#include "text_mode_canvas.hh"
#include "../screen/screen.hh"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace demoscene {

/// Whether a scroll text's last character shows: CHARTEST, GRAPHSCR, VGASCROL and SPIRAL start
/// again one short of their text's end, so its last character, a space, never does.
enum class last_character : std::uint8_t {
    shown,
    hidden
};

/// A scroller's place in its text: next() gives the character there and moves on, round the
/// text's end.
class scroll_text {
public:
    /// @throws std::invalid_argument for an empty @p text, or a one-character one whose last
    ///         character is hidden.
    explicit scroll_text(std::string_view text, last_character last = last_character::shown);

    /// The character at the place; the place moves on to the next.
    [[nodiscard]] unsigned char next() noexcept;

    /// The place: the index of the character next() gives.
    [[nodiscard]] std::size_t position() const noexcept { return m_at; }

    /// Back to the text's first character.
    void restart() noexcept { m_at = 0; }

private:
    std::string_view m_text;
    std::size_t m_end;
    std::size_t m_at = 0;
};

/// Where a scroller is in the glyph coming in: the column (or row) it feeds, each held for some
/// steps.
class glyph_cursor {
public:
    /// A cursor over @p columns columns, each held @p repeat steps, at the first column.
    /// @throws std::invalid_argument for a count below 1.
    explicit glyph_cursor(int columns = rom_glyphs::width, int repeat = 1);

    /// The column the cursor is at.
    [[nodiscard]] int column() const noexcept { return m_step / m_repeat; }

    /// The steps taken in this glyph.
    [[nodiscard]] int step() const noexcept { return m_step; }

    /// Moves a step on. True when that passes the glyph's last column: the cursor is then at the
    /// first column again, for the next glyph.
    [[nodiscard]] bool advance() noexcept;

    /// Back to the first column.
    void restart() noexcept { m_step = 0; }

private:
    int m_steps;
    int m_repeat;
    int m_step = 0;
};

/// Feeds column @p column of glyph @p c into pixel column @p x of @p target from row @p top: glyph
/// row y shows @p colors[y] where its pixel is lit, 0 where not.
/// @throws std::invalid_argument for fewer colours than the glyphs have rows.
/// @throws std::out_of_range for a pixel off the screen, before any is written.
void feed_column(screen& target, int x, int top, const rom_glyphs& glyphs, unsigned char c, int column,
                 std::span <const std::uint8_t> colors);

/// Feeds column @p column of glyph @p c into the last column of @p target from row @p first_row,
/// each glyph row on @p rows_per_pixel rows: @p lit where its pixel is lit, @p unlit where not.
/// @throws std::invalid_argument for fewer than one row a pixel.
/// @throws std::out_of_range for a row of cells not in memory, before any is written.
void feed_cells(text_mode_canvas& target, int first_row, int rows_per_pixel, const rom_glyphs& glyphs,
                unsigned char c, int column, text_cell lit, text_cell unlit);

} // namespace demoscene
