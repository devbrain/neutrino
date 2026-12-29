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

#include "../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>

namespace demoscene {

/// A VGA text mode: 400 scanlines of 80 cells, each 8 pixels wide.
enum class text_mode : std::uint8_t {
    vga_80x25, ///< 25 rows of 8x16 glyphs: the BIOS's mode 3.
    vga_80x50, ///< 50 rows of 8x8 glyphs: mode 3 with the 8x8 font loaded.
};

/// What the pel panning moves when the screen is split: the attribute controller's pixel
/// panning mode bit.
enum class pixel_panning_mode : std::uint8_t {
    whole_screen, ///< The split moves with the rest, as the BIOS leaves it.
    above_split,  ///< Only the part above the split; below it, nothing is panned.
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

/// DAC entry @p i as the BIOS loads it for the colour text modes: the EGA's 64 colours, bits 0-2
/// blue, green and red at two thirds, bits 3-5 a third of each.
/// @throws std::out_of_range for an entry outside 0 to 63.
[[nodiscard]] neutrino::color bios_dac_color(int i);

/**
 * @brief A VGA text screen: video memory of character cells, the character generator's
 *        glyphs, and the registers that place, pan and split what is shown -- scanned out to
 *        640x400 pixels by present().
 *
 * Memory holds 16384 cells (the VGA's 32 KB at B800:0000), 80 to a row. The display shows
 * rows() rows of it from the start address, latched when the scan-out begins. On the scanline
 * after the line compare value it starts over from address 0 and the glyphs' first row, to the
 * frame's end: a split screen. Pel panning moves the screen left by up to 7 pixels, taking the
 * pixels that come in from the next cell of memory; the pixel panning mode says whether the
 * split moves too. Only the first columns_shown columns of the screen show; the rest is border,
 * the colour of DAC entry 0. Horizontal blanking that runs past a line's end blanks the first
 * columns of the next, black. A cell's colours go through the attribute controller's 16
 * registers to the DAC's 256 colours. The cursor lights scanlines of the cell at its location in
 * the cell's foreground colour, blinking with the vertical retraces. A horizontal retrace hook
 * runs before each scanline, as a raster program's loop waiting for each horizontal retrace did:
 * what it sets there applies from that scanline on.
 *
 * Everything starts as the BIOS sets the mode: memory of grey spaces, the mode's ROM font (the
 * engine's BIOS fonts), the EGA-compatible attribute palette and DAC, start address 0, no
 * split, no panning, 80 columns, no blanking past the line's end, and the mode's underline
 * cursor at address 0.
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

    /// A screen in @p mode, as the BIOS sets it. Needs the application running (the canvas it scans out to).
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
    /// The 80 cells of memory row @p row, counted from address 0.
    /// @throws std::out_of_range for a row not wholly in memory.
    [[nodiscard]] std::span <text_cell> row(int row);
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
    /// The split screen starts on the scanline after @p scanline; 399 or more: no split.
    /// @throws std::out_of_range unless 0 to 1023, the register's 10 bits.
    void set_line_compare(int scanline);
    /// Pixels the display moves left. @throws std::out_of_range unless 0 to 7.
    void set_pel_panning(int pixels);
    /// Whether the pel panning moves the split screen too.
    void set_pixel_panning_mode(pixel_panning_mode mode) noexcept;
    /// Columns of the screen that show, from the left. @throws std::out_of_range unless 0 to 80.
    void set_columns_shown(int count);
    /// The CRTC's 6-bit end horizontal blanking value. Blanking starts at character 80 of the 100
    /// a line takes and ends at the first character whose count's low 6 bits are @p value: 17 to
    /// 35 end it in the same line (the BIOS sets 34); any other value runs it into the next line,
    /// blanking that many of its first columns (2: columns 0 and 1).
    /// @throws std::out_of_range unless 0 to 63.
    void set_end_horizontal_blanking(int value);
    /// The memory cell the cursor is on. @throws std::out_of_range outside memory.
    void set_cursor_location(int address);
    /// The first glyph row the cursor lights; none when it is past the end one.
    /// @throws std::out_of_range unless 0 to 31.
    void set_cursor_start(int scanline);
    /// The last glyph row the cursor lights. @throws std::out_of_range unless 0 to 31.
    void set_cursor_end(int scanline);
    /// Shows or hides the cursor: the cursor start register's disable bit.
    void set_cursor_visible(bool visible) noexcept;
    /// The DAC entry attribute colour @p index shows. @throws std::out_of_range unless @p index
    /// is 0 to 15.
    void set_attribute_palette(int index, std::uint8_t dac_index);
    /// DAC entry @p index @p c, 8 bits a component. @throws std::out_of_range unless 0 to 255.
    void set_palette_color(int index, const neutrino::color& c);
    /// DAC entry @p index from the DAC's 6 bits a component, shown as the VGA shows them: 63 is
    /// 255. @throws std::out_of_range unless 0 to 255.
    void set_palette_color(int index, dac_color c);
    /// The colour of DAC entry @p index. @throws std::out_of_range unless 0 to 255.
    [[nodiscard]] neutrino::color get_palette_color(int index) const;
    /// Runs @p hook before each scanline is scanned out; an empty one: none. A hook may replace
    /// or remove itself: the new one runs from the next scanline.
    void on_horizontal_retrace(retrace_hook hook);
    /// A vertical retrace passes, as at the end of each frame the VGA shows (70 a second): the
    /// cursor blinks with them, shown for 8, hidden for 8.
    void vertical_retrace() noexcept;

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
    pixel_panning_mode m_pixel_panning_mode = pixel_panning_mode::whole_screen;
    int m_columns_shown = columns;
    int m_blanked_columns = 0;              // of a line's first, by the end horizontal blanking
    int m_cursor_location = 0;
    int m_cursor_start = 0;
    int m_cursor_end = 0;
    bool m_cursor_visible = true;
    unsigned m_vertical_retraces = 0;
    retrace_hook m_retrace;
    neutrino::rgba_canvas m_pixels;
};

/// Splits @p screen so that its last @p rows rows show at the top, pel-panned, and below them
/// memory from address 0, unpanned: the band of a hardware-smooth scroller and its caption.
/// @throws std::out_of_range for a band of no rows or of more than the screen has.
void set_split_band(text_mode_canvas& screen, int rows);

/// Defines characters @p first to @p first + glyph height - 1 of @p screen as dashes: character
/// @p first + i is blank but for row i, which is @p bits. A text-mode sine scroller puts a font
/// pixel on any scanline with them.
/// @throws std::out_of_range for characters past 255.
void define_row_glyphs(text_mode_canvas& screen, std::uint8_t first, std::uint8_t bits);

} // namespace demoscene
