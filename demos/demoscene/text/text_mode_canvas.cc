#include "text_mode_canvas.hh"
#include "cp437.hh"
#include "rom_glyphs.hh"

#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

// The attribute controller's registers as the BIOS sets them for the colour text modes.
constexpr std::array <std::uint8_t, 16> bios_attribute_palette = {
    0, 1, 2, 3, 4, 5, 20, 7, 56, 57, 58, 59, 60, 61, 62, 63,
};

[[noreturn]] void out_of_range(const std::string& what) {
    throw std::out_of_range("text_mode_canvas: " + what);
}

// The character clocks a line takes in the BIOS's text modes, and the one blanking starts at.
constexpr int horizontal_total = 100;
constexpr int start_horizontal_blanking = 80;

} // namespace

neutrino::color bios_dac_color(int i) {
    if (i < 0 || i > 63) {
        throw std::out_of_range("bios_dac_color: the BIOS loads entries 0 to 63, not " + std::to_string(i));
    }
    const auto channel = [i](int high, int low) {
        return static_cast <std::uint8_t>(((i >> high) & 1) * 42 + ((i >> low) & 1) * 21);
    };
    return neutrino::from_vga6(channel(2, 5), channel(1, 4), channel(0, 3));
}

void set_split_band(text_mode_canvas& screen, int rows) {
    if (rows < 1 || rows > screen.rows()) {
        throw std::out_of_range("set_split_band: " + std::to_string(rows) + " rows, on a screen of "
                                + std::to_string(screen.rows()));
    }
    screen.set_start_address((screen.rows() - rows) * text_mode_canvas::columns);
    screen.set_line_compare(rows * screen.glyph_height());
    screen.set_pixel_panning_mode(pixel_panning_mode::above_split);
}

void define_row_glyphs(text_mode_canvas& screen, std::uint8_t first, std::uint8_t bits) {
    const auto height = static_cast <std::size_t>(screen.glyph_height());
    if (first + height > 256) {
        throw std::out_of_range("define_row_glyphs: characters " + std::to_string(first) + " on are fewer than "
                                + std::to_string(height));
    }
    std::vector <std::uint8_t> rows(height);
    for (std::size_t i = 0; i < height; ++i) {
        std::fill(rows.begin(), rows.end(), std::uint8_t{0});
        rows[i] = bits;
        screen.set_glyph(static_cast <std::uint8_t>(first + i), rows);
    }
}

text_mode_canvas text_mode_canvas::create(text_mode mode) {
    text_mode_canvas screen(mode, neutrino::rgba_canvas::create(pixel_size));
    const rom_glyphs rom = rom_glyphs::of(mode == text_mode::vga_80x25 ? neutrino::bios_font::vga_8x16
                                                                        : neutrino::bios_font::cga_8x8);
    for (std::size_t c = 0; c < screen.m_glyphs.size(); ++c) {
        const std::span <const std::uint8_t> glyph = rom.glyph(static_cast <unsigned char>(c));
        std::copy(glyph.begin(), glyph.end(), screen.m_glyphs[c].begin());
    }
    return screen;
}

text_mode_canvas::text_mode_canvas(text_mode mode, neutrino::rgba_canvas pixels)
    : m_mode(mode),
      m_memory(memory_size),
      m_attribute_palette(bios_attribute_palette),
      m_pixels(std::move(pixels)) {
    // The DAC's first 64 entries hold the EGA's 64 colours, as the BIOS loads them: bits 0-2
    // are blue, green and red at two thirds, bits 3-5 add a third of each.
    for (int i = 0; i < 64; ++i) {
        m_dac[static_cast <std::size_t>(i)] = bios_dac_color(i);
    }
    for (std::size_t i = 64; i < m_dac.size(); ++i) {
        m_dac[i] = neutrino::color(0, 0, 0);
    }
    // The underline cursor: the glyph's next-to-last two rows.
    m_cursor_start = glyph_height() == 16 ? 13 : 6;
    m_cursor_end = glyph_height() == 16 ? 14 : 7;
}

text_cell& text_mode_canvas::cell(int column, int row) {
    const long address = static_cast <long>(row) * columns + column;
    if (column < 0 || column >= columns || row < 0 || address >= memory_size) {
        out_of_range("no cell at column " + std::to_string(column) + ", row " + std::to_string(row));
    }
    return m_memory[static_cast <std::size_t>(address)];
}

std::span <text_cell> text_mode_canvas::row(int row) {
    const long address = static_cast <long>(row) * columns;
    if (row < 0 || address + columns > memory_size) {
        out_of_range("no whole row " + std::to_string(row) + " in memory");
    }
    return std::span <text_cell>(m_memory).subspan(static_cast <std::size_t>(address), columns);
}

void text_mode_canvas::clear(text_cell c) {
    std::fill(m_memory.begin(), m_memory.end(), c);
}

void text_mode_canvas::write(int column, int row, std::string_view text, std::uint8_t attribute) {
    text_cell* first = &cell(column, row);
    const std::string bytes = to_cp437(text);
    const auto address = static_cast <std::size_t>(first - m_memory.data());
    const std::size_t room = std::min(static_cast <std::size_t>(columns - column), m_memory.size() - address);
    for (std::size_t i = 0; i < bytes.size() && i < room; ++i) {
        first[i] = text_cell{static_cast <std::uint8_t>(bytes[i]), attribute};
    }
}

std::span <const std::uint8_t> text_mode_canvas::glyph(std::uint8_t character) const noexcept {
    return std::span <const std::uint8_t>(m_glyphs[character]).first(static_cast <std::size_t>(glyph_height()));
}

void text_mode_canvas::set_glyph(std::uint8_t character, std::span <const std::uint8_t> rows) {
    if (rows.size() > static_cast <std::size_t>(glyph_height())) {
        out_of_range(std::to_string(rows.size()) + " glyph rows, more than the mode's "
                     + std::to_string(glyph_height()));
    }
    auto& g = m_glyphs[character];
    g.fill(0);
    std::copy(rows.begin(), rows.end(), g.begin());
}

void text_mode_canvas::set_start_address(int address) {
    if (address < 0 || address >= memory_size) {
        out_of_range("start address " + std::to_string(address) + " outside memory");
    }
    m_start_address = address;
}

void text_mode_canvas::set_line_compare(int scanline) {
    if (scanline < 0 || scanline > 1023) {
        out_of_range("line compare " + std::to_string(scanline));
    }
    m_line_compare = scanline;
}

void text_mode_canvas::set_pel_panning(int pixels) {
    if (pixels < 0 || pixels > 7) {
        out_of_range("pel panning " + std::to_string(pixels));
    }
    m_pel_panning = pixels;
}

void text_mode_canvas::set_pixel_panning_mode(pixel_panning_mode mode) noexcept {
    m_pixel_panning_mode = mode;
}

void text_mode_canvas::set_columns_shown(int count) {
    if (count < 0 || count > columns) {
        out_of_range(std::to_string(count) + " columns shown");
    }
    m_columns_shown = count;
}

void text_mode_canvas::set_end_horizontal_blanking(int value) {
    if (value < 0 || value > 63) {
        out_of_range("end horizontal blanking " + std::to_string(value));
    }
    // The first character after blanking starts whose count's low 6 bits are the value ends it.
    m_blanked_columns = 0;
    for (int k = 1; k < horizontal_total; ++k) {
        const int character = (start_horizontal_blanking + k) % horizontal_total;
        if (character % 64 == value) {
            m_blanked_columns = start_horizontal_blanking + k >= horizontal_total ? character : 0;
            break;
        }
    }
}

void text_mode_canvas::set_cursor_location(int address) {
    if (address < 0 || address >= memory_size) {
        out_of_range("cursor location " + std::to_string(address) + " outside memory");
    }
    m_cursor_location = address;
}

void text_mode_canvas::set_cursor_start(int scanline) {
    if (scanline < 0 || scanline > 31) {
        out_of_range("cursor start " + std::to_string(scanline));
    }
    m_cursor_start = scanline;
}

void text_mode_canvas::set_cursor_end(int scanline) {
    if (scanline < 0 || scanline > 31) {
        out_of_range("cursor end " + std::to_string(scanline));
    }
    m_cursor_end = scanline;
}

void text_mode_canvas::set_cursor_visible(bool visible) noexcept {
    m_cursor_visible = visible;
}

void text_mode_canvas::set_attribute_palette(int index, std::uint8_t dac_index) {
    if (index < 0 || index > 15) {
        out_of_range("attribute palette register " + std::to_string(index));
    }
    m_attribute_palette[static_cast <std::size_t>(index)] = dac_index;
}

void text_mode_canvas::set_palette_color(int index, const neutrino::color& c) {
    if (index < 0 || index > 255) {
        out_of_range("DAC entry " + std::to_string(index));
    }
    m_dac[static_cast <std::size_t>(index)] = c;
}

void text_mode_canvas::set_palette_color(int index, dac_color c) {
    set_palette_color(index, neutrino::from_vga6(c.r, c.g, c.b));
}

neutrino::color text_mode_canvas::get_palette_color(int index) const {
    if (index < 0 || index > 255) {
        out_of_range("DAC entry " + std::to_string(index));
    }
    return m_dac[static_cast <std::size_t>(index)];
}

void text_mode_canvas::on_horizontal_retrace(retrace_hook hook) {
    m_retrace = std::move(hook);
}

void text_mode_canvas::vertical_retrace() noexcept {
    ++m_vertical_retraces;
}

void text_mode_canvas::scan_out() {
    const int height = glyph_height();
    const int start = m_start_address;
    const bool cursor_on = m_cursor_visible && m_vertical_retraces % 16 < 8;
    const std::uint32_t blank = neutrino::to_rgba32(neutrino::color(0, 0, 0));
    int split_start = -1;   // the scanline the split screen began on; none yet
    WITH_PIXELS(m_pixels, px) {
        for (int y = 0; y < scanlines; ++y) {
            if (m_retrace) {
                const retrace_hook hook = m_retrace;    // the hook may replace or remove itself
                hook(*this, y);
            }
            if (y == m_line_compare + 1) {
                split_start = y;
            }
            const bool split = split_start >= 0;
            const int line = split ? y - split_start : y;
            const int row_address = (split ? 0 : start) + line / height * columns;
            const int glyph_row = line % height;
            const int pan = split && m_pixel_panning_mode == pixel_panning_mode::above_split ? 0 : m_pel_panning;
            const bool cursor_row = cursor_on && glyph_row >= m_cursor_start && glyph_row <= m_cursor_end;
            std::array <std::uint32_t, 16> ink{};
            for (std::size_t i = 0; i < ink.size(); ++i) {
                ink[i] = neutrino::to_rgba32(m_dac[m_attribute_palette[i]]);
            }
            const std::uint32_t border = neutrino::to_rgba32(m_dac[0]);
            const int blanked = m_blanked_columns * 8;
            const int shown = m_columns_shown * 8;
            const auto out = px.row(y);
            for (int x = 0; x < pixel_size.width; ++x) {
                if (x < blanked || x >= shown) {
                    out[static_cast <std::size_t>(x)] = x < blanked ? blank : border;
                    continue;
                }
                const int sx = x + pan;
                const int address = (row_address + sx / 8) % memory_size;
                const text_cell& c = m_memory[static_cast <std::size_t>(address)];
                const bool lit = glyph_bit(m_glyphs[c.character][static_cast <std::size_t>(glyph_row)], sx % 8)
                                 || (cursor_row && address == m_cursor_location);
                out[static_cast <std::size_t>(x)] = ink[lit ? (c.attribute & 0x0Fu) : (c.attribute >> 4)];
            }
        }
    }
}

neutrino::color text_mode_canvas::get_pixel(int x, int y) const {
    return m_pixels.get_pixel(x, y);
}

void text_mode_canvas::present(const neutrino::rect& dst) {
    scan_out();
    m_pixels.present(dst);
}

} // namespace demoscene
