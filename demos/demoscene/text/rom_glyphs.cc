#include "rom_glyphs.hh"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>

namespace demoscene {

rom_glyphs rom_glyphs::of(neutrino::bios_font font) {
    const std::span <const std::uint8_t> rows = neutrino::bios_font_rows(font);
    return {rows, static_cast <int>(rows.size() / 256)};
}

std::span <const std::uint8_t> rom_glyphs::glyph(unsigned char c) const noexcept {
    const auto height = static_cast <std::size_t>(m_height);
    return m_rows.subspan(c * height, height);
}

std::uint8_t rom_glyphs::row(unsigned char c, int row) const {
    if (row < 0 || row >= m_height) {
        throw std::out_of_range("rom_glyphs: no row " + std::to_string(row) + " in a glyph of "
                                + std::to_string(m_height));
    }
    return m_rows[c * static_cast <std::size_t>(m_height) + static_cast <std::size_t>(row)];
}

bool rom_glyphs::lit(unsigned char c, int row, int column) const {
    const std::uint8_t bits = this->row(c, row);
    return column >= 0 && column < width && ((bits << column) & 0x80) != 0;
}

} // namespace demoscene
