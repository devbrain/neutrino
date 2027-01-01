#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/video/text/font.hh>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace demoscene {

/// Whether pixel @p column, 0 to 7 from the left, of a glyph's row @p bits is lit: the leftmost
/// pixel is bit 7.
[[nodiscard]] constexpr bool glyph_bit(std::uint8_t bits, int column) noexcept {
    return ((bits << column) & 0x80) != 0;
}

/**
 * @brief A BIOS ROM font as int 10h function 1130h hands it to a program: 256 glyphs in CP437
 *        order, 8 pixels wide, a byte a row with the leftmost pixel in bit 7.
 *
 * A view of the engine's table (`neutrino::bios_font_rows`): cheap to copy, and it needs no
 * application running.
 */
class rom_glyphs {
public:
    static constexpr int width = 8;

    /// The ROM table of @p font: `bios_font::cga_8x8` is the font a VGA keeps for 8x8 cells
    /// (Bas van Gaalen's `getfont(font8x8)`, INT 43h), `vga_8x16` the one of mode 3.
    /// @throws std::runtime_error for a value that names no BIOS font.
    [[nodiscard]] static rom_glyphs of(neutrino::bios_font font);

    /// The glyphs' rows: 8, 14 or 16.
    [[nodiscard]] int height() const noexcept { return m_height; }

    /// The rows of glyph @p c, top first.
    [[nodiscard]] std::span <const std::uint8_t> glyph(unsigned char c) const noexcept;

    /// Row @p row of glyph @p c, the leftmost pixel in bit 7.
    /// @throws std::out_of_range for a row outside 0 to height() - 1.
    [[nodiscard]] std::uint8_t row(unsigned char c, int row) const;

    /// Whether pixel (@p column, @p row) of glyph @p c is lit, column 0 the leftmost. A column
    /// outside 0 to 7 is unlit, as a shift of the row's byte past its bits reads it.
    /// @throws std::out_of_range for a row outside 0 to height() - 1.
    [[nodiscard]] bool lit(unsigned char c, int row, int column) const;

private:
    rom_glyphs(std::span <const std::uint8_t> rows, int height) noexcept
        : m_rows(rows), m_height(height) {}

    std::span <const std::uint8_t> m_rows;
    int m_height;
};

/// Where a run of @p size starts to be centred in @p width: (width - size) / 2, rounded towards 0
/// as Pascal's `div` and C's `/` round.
[[nodiscard]] constexpr int centred(int width, int size) noexcept {
    return (width - size) / 2;
}

/**
 * @brief Calls @p f for each lit pixel of @p text in @p glyphs, a glyph every 8 pixels to the
 *        right of @p origin: character by character, each glyph top row first, left to right.
 *
 * That is the order Bas van Gaalen's `writetxt` and Gardhage's `RETRO_PutString` draw in, so a
 * writer whose pixels overlap, or that takes a random number a pixel, comes out as theirs. @p f
 * takes the pixel's (x, y), or (x, y, row, column) with the pixel's row and column in its glyph.
 */
template <class F>
void for_each_text_pixel(const rom_glyphs& glyphs, std::string_view text, neutrino::point origin, F&& f) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast <unsigned char>(text[i]);
        const int left = origin.x + static_cast <int>(i) * rom_glyphs::width;
        for (int row = 0; row < glyphs.height(); ++row) {
            for (int column = 0; column < rom_glyphs::width; ++column) {
                if (glyphs.lit(c, row, column)) {
                    if constexpr (std::invocable <F&, int, int, int, int>) {
                        f(left + column, origin.y + row, row, column);
                    } else {
                        f(left + column, origin.y + row);
                    }
                }
            }
        }
    }
}

} // namespace demoscene
