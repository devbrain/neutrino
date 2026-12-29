#include "text_mode_canvas.hh"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/with_blocks.hh>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

// The character each CP437 byte shows: 0x00 is blank, 0x01-0x1F and 0x7F the PC's pictures.
constexpr std::array <char32_t, 256> cp437 = {
    0x0000, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022,  // 0x00
    0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,  // 0x08
    0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8,  // 0x10
    0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC,  // 0x18
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,  // 0x20
    0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,  // 0x28
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,  // 0x30
    0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,  // 0x38
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047,  // 0x40
    0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,  // 0x48
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057,  // 0x50
    0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,  // 0x58
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067,  // 0x60
    0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,  // 0x68
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077,  // 0x70
    0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x2302,  // 0x78
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,  // 0x80
    0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,  // 0x88
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,  // 0x90
    0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,  // 0x98
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,  // 0xA0
    0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,  // 0xA8
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,  // 0xB0
    0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,  // 0xB8
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,  // 0xC0
    0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,  // 0xC8
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,  // 0xD0
    0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,  // 0xD8
    0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,  // 0xE0
    0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,  // 0xE8
    0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248,  // 0xF0
    0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,  // 0xF8
};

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

// @p cp as UTF-8.
[[nodiscard]] std::string utf8(char32_t cp) {
    std::string out;
    if (cp < 0x80) {
        out += static_cast <char>(cp);
    } else if (cp < 0x800) {
        out += static_cast <char>(0xC0 | (cp >> 6));
        out += static_cast <char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast <char>(0xE0 | (cp >> 12));
        out += static_cast <char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast <char>(0x80 | (cp & 0x3F));
    }
    return out;
}

// The CP437 byte of @p cp; '?' for none.
[[nodiscard]] std::uint8_t cp437_byte(char32_t cp) {
    if (cp >= 0x20 && cp < 0x7F) {
        return static_cast <std::uint8_t>(cp);
    }
    for (std::size_t i = 1; i < cp437.size(); ++i) {
        if (cp437[i] == cp) {
            return static_cast <std::uint8_t>(i);
        }
    }
    return '?';
}

} // namespace

std::string to_cp437(std::string_view utf8_text) {
    std::string out;
    for (std::size_t i = 0; i < utf8_text.size();) {
        const auto lead = static_cast <unsigned char>(utf8_text[i]);
        // The bytes of the sequence @c lead starts; 0 for a byte no sequence starts with.
        const std::size_t n = lead < 0x80 ? 1 : lead < 0xC2 ? 0 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3
                            : lead < 0xF5 ? 4 : 0;
        char32_t cp = n <= 1 ? lead : lead & (0x7Fu >> n);
        std::size_t k = 1;
        while (k < n && i + k < utf8_text.size()) {
            const auto next = static_cast <unsigned char>(utf8_text[i + k]);
            if ((next & 0xC0u) != 0x80u) {
                break;
            }
            cp = (cp << 6) | (next & 0x3Fu);
            ++k;
        }
        // A broken sequence is one '?'; the byte that broke it starts the next.
        out += n != 0 && k == n ? static_cast <char>(cp437_byte(cp)) : '?';
        i += k;
    }
    return out;
}

std::vector <std::uint8_t> rom_font(text_mode mode) {
    const int height = mode == text_mode::vga_80x25 ? 16 : 8;
    const neutrino::font rom = neutrino::font::create(mode == text_mode::vga_80x25 ? neutrino::bios_font::vga_8x16
                                                                                    : neutrino::bios_font::cga_8x8);
    std::vector <std::uint8_t> bytes(cp437.size() * static_cast <std::size_t>(height));
    for (std::size_t c = 1; c < cp437.size(); ++c) {
        if (!neutrino::has_glyph(rom, cp437[c])) {
            throw std::logic_error("rom_font: the BIOS font has no glyph for CP437 byte " + std::to_string(c));
        }
        const neutrino::bitmask mask = neutrino::text_mask(utf8(cp437[c]), rom);
        if (mask.width() == 0) {
            continue;   // a space: the layout gives trailing blanks no width
        }
        if (mask.width() != 8 || mask.height() != height) {
            throw std::logic_error("rom_font: the BIOS font's glyph " + std::to_string(c) + " is "
                                   + std::to_string(mask.width()) + "x" + std::to_string(mask.height())
                                   + " pixels, not 8x" + std::to_string(height));
        }
        for (int y = 0; y < height; ++y) {
            std::uint8_t bits = 0;
            for (int x = 0; x < 8; ++x) {
                if (mask.get(x, y)) {
                    bits = static_cast <std::uint8_t>(bits | (0x80u >> x));
                }
            }
            bytes[c * static_cast <std::size_t>(height) + static_cast <std::size_t>(y)] = bits;
        }
    }
    return bytes;
}

text_mode_canvas text_mode_canvas::create(text_mode mode) {
    text_mode_canvas screen(mode, neutrino::rgba_canvas::create(pixel_size));
    const std::vector <std::uint8_t> rom = rom_font(mode);
    const auto height = static_cast <std::size_t>(screen.glyph_height());
    for (std::size_t c = 0; c < screen.m_glyphs.size(); ++c) {
        std::copy_n(rom.begin() + static_cast <std::ptrdiff_t>(c * height), height, screen.m_glyphs[c].begin());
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
        const auto channel = [i](int high, int low) {
            return static_cast <std::uint8_t>(((i >> high) & 1) * 42 + ((i >> low) & 1) * 21);
        };
        m_dac[static_cast <std::size_t>(i)] = neutrino::from_vga6(channel(2, 5), channel(1, 4), channel(0, 3));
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
                const bool lit = ((m_glyphs[c.character][static_cast <std::size_t>(glyph_row)] << (sx % 8)) & 0x80) != 0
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
