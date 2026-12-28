#pragma once

// The VGA's text modes, for the effects that scroll text the way programs did on them: 80
// columns of character cells scanned out to 640x400 pixels -- twice the 320x200 screen, shown
// over the same viewport -- with the registers the old scrollers programmed.

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>

namespace demoscene {

/// A VGA text mode: 400 scanlines of 80 cells, each 8 pixels wide.
enum class text_mode : std::uint8_t {
    vga_80x25, ///< 25 rows of 8x16 glyphs: the BIOS's mode 3.
    vga_80x50, ///< 50 rows of 8x8 glyphs: mode 3 with the 8x8 font loaded.
};

/// A cell of video memory: a CP437 character and its attribute -- the foreground colour in the
/// low four bits, the background in the high four (bit 7 brightens it, as with blinking off).
struct text_cell {
    std::uint8_t character = ' ';
    std::uint8_t attribute = 0x07;

    friend bool operator==(const text_cell&, const text_cell&) = default;
};

/// @p utf8 as CP437 bytes, a byte for each character; one CP437 lacks is '?'.
[[nodiscard]] std::string to_cp437(std::string_view utf8);

/// The ROM font @p mode loads, as the BIOS hands it to a program (int 10h, function 1130h): 256
/// glyphs of 16 rows (8 for vga_80x50), a byte a row, the leftmost pixel in bit 7 -- glyph @c c
/// row @c y at <tt>c * rows + y</tt>. Made from the engine's BIOS fonts; needs the application
/// running.
[[nodiscard]] std::vector <std::uint8_t> rom_font(text_mode mode);

/**
 * @brief A VGA text screen: video memory of character cells, the character generator's
 *        glyphs, and the registers that place, pan and split what is shown -- scanned out to
 *        640x400 pixels by present().
 *
 * Memory holds 16384 cells (the VGA's 32 KB at B800:0000), 80 to a row. The display shows
 * rows() rows of it from the start address, latched when the scan-out begins. From the line
 * compare scanline on, it shows memory from address 0 again, not panned: a split screen. Pel
 * panning moves the part above it left by up to 7 pixels, taking the pixels that come in from
 * the next cell of memory. Only the first columns_shown columns of the screen show; the rest is
 * border, the colour of DAC entry 0. A cell's colours go through the attribute controller's 16
 * registers to the DAC's 256 colours. A horizontal retrace hook runs before each scanline, as a
 * raster program's loop waiting for each horizontal retrace did: what it sets there applies from
 * that scanline on.
 *
 * Everything starts as the BIOS sets the mode: memory of grey spaces, the mode's ROM font (the
 * engine's BIOS fonts), the EGA-compatible attribute palette and DAC, start address 0, no
 * split, no panning, 80 columns.
 *
 * Move-only, as the canvas it scans out to is.
 */
class text_mode_canvas {
public:
    static constexpr int columns = 80;                    ///< Cells in a row of memory and of the screen.
    static constexpr int memory_size = 16384;             ///< Cells of video memory.
    static constexpr int scanlines = 400;                 ///< Pixel rows of the screen.
    static constexpr neutrino::dim pixel_size{columns * 8, scanlines};

    /// What runs before scanline @p scanline is scanned out.
    using retrace_hook = std::function <void(text_mode_canvas& screen, int scanline)>;

    /// A screen in @p mode, as the BIOS sets it. Needs the application running (the fonts).
    [[nodiscard]] static text_mode_canvas create(text_mode mode);

    text_mode_canvas(text_mode_canvas&&) noexcept = default;
    text_mode_canvas& operator=(text_mode_canvas&&) noexcept = default;
    text_mode_canvas(const text_mode_canvas&) = delete;
    text_mode_canvas& operator=(const text_mode_canvas&) = delete;
    ~text_mode_canvas() = default;

    [[nodiscard]] text_mode mode() const noexcept { return m_mode; }
    /// Rows of cells on the screen: 25 or 50.
    [[nodiscard]] int rows() const noexcept { return scanlines / glyph_height(); }
    /// Pixel rows of a glyph: 16 or 8.
    [[nodiscard]] int glyph_height() const noexcept { return m_mode == text_mode::vga_80x25 ? 16 : 8; }

    /// Video memory, 80 cells to a row.
    [[nodiscard]] std::span <text_cell> memory() noexcept { return m_memory; }
    [[nodiscard]] std::span <const text_cell> memory() const noexcept { return m_memory; }
    /// The cell in @p column of memory row @p row, counted from address 0.
    /// @throws std::out_of_range for a cell outside memory.
    [[nodiscard]] text_cell& cell(int column, int row);
    /// Every cell of memory @p c.
    void clear(text_cell c = {});
    /// @p text (UTF-8) from @p column of memory row @p row on, in @p attribute, as to_cp437()
    /// gives it; the row's end, or memory's, cuts it.
    /// @throws std::out_of_range for a first cell outside memory.
    void write(int column, int row, std::string_view text, std::uint8_t attribute);

    /// The glyph of @p character: glyph_height() rows, a byte each, the leftmost pixel in bit 7.
    [[nodiscard]] std::span <const std::uint8_t> glyph(std::uint8_t character) const noexcept;
    /// Redefines @p character, as a program writing the character generator's memory did: its
    /// rows from @p rows, the ones after them blank.
    /// @throws std::out_of_range for more than glyph_height() rows.
    void set_glyph(std::uint8_t character, std::span <const std::uint8_t> rows);

    /// The memory cell the display starts at. @throws std::out_of_range outside memory.
    void set_start_address(int address);
    /// The scanline the split screen starts at; scanlines or more: no split.
    /// @throws std::out_of_range for a negative one.
    void set_line_compare(int scanline);
    /// Pixels the display above the split moves left. @throws std::out_of_range unless 0 to 7.
    void set_pel_panning(int pixels);
    /// Columns of the screen that show, from the left. @throws std::out_of_range unless 0 to 80.
    void set_columns_shown(int count);
    /// The DAC entry attribute colour @p index shows. @throws std::out_of_range unless @p index
    /// is 0 to 15.
    void set_attribute_palette(int index, std::uint8_t dac_index);
    /// Sets DAC entry @p index. @throws std::out_of_range unless 0 to 255.
    void set_dac_color(int index, const neutrino::color& c);
    /// DAC entry @p index. @throws std::out_of_range unless 0 to 255.
    [[nodiscard]] neutrino::color get_dac_color(int index) const;
    /// Runs @p hook before each scanline is scanned out; an empty one: none. A hook may replace
    /// or remove itself: the new one runs from the next scanline.
    void on_horizontal_retrace(retrace_hook hook);

    /// Scans memory out to the pixels, as the VGA does for a frame.
    void scan_out();
    /// The colour of the pixel at (@p x, @p y), as last scanned out. Transparent black off the
    /// screen, as canvas::get_pixel().
    [[nodiscard]] neutrino::color get_pixel(int x, int y) const;
    /// scan_out(), then shows the pixels stretched over @p dst, as canvas::present(dst).
    void present(const neutrino::rect& dst);

private:
    text_mode_canvas(text_mode mode, neutrino::rgba_canvas pixels);

    text_mode m_mode;
    std::vector <text_cell> m_memory;
    std::array <std::array <std::uint8_t, 32>, 256> m_glyphs{};
    std::array <std::uint8_t, 16> m_attribute_palette{};
    std::array <neutrino::color, 256> m_dac{};
    int m_start_address = 0;
    int m_line_compare = 1023;
    int m_pel_panning = 0;
    int m_columns_shown = columns;
    retrace_hook m_retrace;
    neutrino::rgba_canvas m_pixels;
};

} // namespace demoscene
