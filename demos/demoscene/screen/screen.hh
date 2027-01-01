#pragma once

#include "display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace demoscene {

/**
 * @brief A ported program's screen memory: its display's palette indices, row after row with no
 *        padding, the palette, and the indexed canvas present() scans them out to.
 *
 * It starts as its display starts: every pixel 0, the display's palette and maximum scan line,
 * start address 0 and no split. Its names are the indexed canvas's where the operation is the
 * same; set_start_address() and set_line_compare() are named and bounded as the text mode
 * canvas's, but where the text mode canvas wraps an address past the end of its memory to its
 * first, as the VGA wraps its own memory, the screen shows entry 0 past the end of its pixels.
 * pixels() is for the programs that index the screen as one array. A palette entry is set in 8
 * bits from a colour, or in the DAC's 6 from a dac_color, which shows as the display shows 6-bit
 * values: a bare <tt>{r, g, b}</tt> names neither, so it does not compile.
 *
 * Move-only, as the canvas is. A screen moved from is 0x0: its pixel calls do nothing, row() and
 * set_start_address() throw std::out_of_range, present() std::logic_error, and its palette calls
 * fail as the moved-from canvas's do.
 */
class screen {
public:
    /// What runs before scanline @p scanline is scanned out.
    using retrace_hook = std::function <void(screen& s, int scanline)>;

    /// A screen of @p d, as it starts. Needs the application running (the canvas).
    /// @throws std::invalid_argument for a display whose picture is not a whole number of its
    ///         pixels, whose maximum scan line set_max_scan_line() would refuse, or whose
    ///         retraces a second are not positive.
    [[nodiscard]] static screen create(const display& d);

    screen(screen&& other) noexcept;
    screen& operator=(screen&& other) noexcept;
    screen(const screen&) = delete;
    screen& operator=(const screen&) = delete;
    ~screen() = default;

    [[nodiscard]] neutrino::dim size() const noexcept { return m_display.size; }
    [[nodiscard]] int width() const noexcept { return m_display.size.width; }
    [[nodiscard]] int height() const noexcept { return m_display.size.height; }
    /// The middle pixel: (width / 2, height / 2).
    [[nodiscard]] neutrino::point centre() const noexcept { return {width() / 2, height() / 2}; }

    /// The palette indices, row after row.
    [[nodiscard]] std::span <std::uint8_t> pixels() noexcept { return m_pixels; }
    [[nodiscard]] std::span <const std::uint8_t> pixels() const noexcept { return m_pixels; }
    /// Row @p y's palette indices. @throws std::out_of_range for a row off the screen.
    [[nodiscard]] std::span <std::uint8_t> row(int y);
    [[nodiscard]] std::span <const std::uint8_t> row(int y) const;

    /// Every pixel @p c.
    void clear(std::uint8_t c = 0) noexcept;
    /// The pixel at (@p x, @p y) @p c; nothing off the screen.
    void draw_point(int x, int y, std::uint8_t c) noexcept;
    /// The pixel at @p p @p c. @see draw_point(int, int, std::uint8_t)
    void draw_point(const neutrino::point& p, std::uint8_t c) noexcept { draw_point(p.x, p.y, c); }
    /// The palette index of the pixel at (@p x, @p y); 0 off the screen, as the canvas's.
    [[nodiscard]] std::uint8_t get_index(int x, int y) const noexcept;
    /// The palette index of the pixel at @p p. @see get_index(int, int) const
    [[nodiscard]] std::uint8_t get_index(const neutrino::point& p) const noexcept { return get_index(p.x, p.y); }

    /// Palette entry @p index @p c, 8 bits a component. @throws std::out_of_range unless 0 to 255.
    void set_palette_color(int index, const neutrino::color& c);
    /// Palette entry @p index from the DAC's 6 bits a component, shown as the display shows them.
    /// @throws std::out_of_range unless 0 to 255.
    void set_palette_color(int index, dac_color c);
    /// The colour of palette entry @p index, as set. @throws std::out_of_range unless 0 to 255.
    [[nodiscard]] neutrino::color get_palette_color(int index) const;
    /// Palette entries from @p first on @p colors, 8 bits a component.
    /// @throws std::out_of_range unless the run is within entries 0 to 255: @p first 0 to 256
    ///         less its size.
    void set_palette(int first, std::span <const neutrino::color> colors);
    /// Palette entries from @p first on @p colors, the DAC's 6 bits a component, shown as the
    /// display shows them.
    /// @throws std::out_of_range unless the run is within entries 0 to 255: @p first 0 to 256
    ///         less its size.
    void set_palette(int first, std::span <const dac_color> colors);
    /// @p pal's colours as entries 0 up, and the entries past its end black.
    /// @throws std::invalid_argument for a palette that is invalid, empty or has more than 256
    ///         colours.
    void set_palette(const neutrino::palette& pal);

    /// The CRTC's maximum scan line register, its low five bits: each row is shown on @p value + 1
    /// of the display's scanlines, from the first row.
    /// @throws std::invalid_argument for a @p value past 31, or one whose rows would start
    ///         partway down the scanlines a row of the picture stands for: on mode 13h's 200
    ///         rows, two scanlines each, an even one.
    void set_max_scan_line(int value);
    /// The CRTC's start address: the pixel of memory, an index of pixels(), the display starts
    /// at. A program's register value counts addresses: a cell each on unchained_80x400, four
    /// pixels on unchained_320x800. @throws std::out_of_range outside memory.
    void set_start_address(int pixel);
    /// The CRTC's line compare: the scanlines after @p scanline show memory again from its first
    /// pixel, their rows counted from 0; the display's last scanline or more: no split.
    /// @throws std::out_of_range unless 0 to 1023, the register's 10 bits.
    void set_line_compare(int scanline);
    /// The CRTC's offset: the pixels of memory from a row's first to the next row's, which a
    /// row starts on from the one before at its first scanline; it starts as the width. A
    /// program's register value counts eight pixels on mode 13h: its 40 is a row of 320.
    /// @throws std::out_of_range for a negative @p pixels.
    void set_offset(int pixels);
    /// Runs @p hook before each scanline is scanned out; an empty one: none. A hook may replace
    /// or remove itself: the new one runs from the next scanline. The offset it sets counts from
    /// the scanline it runs before; the palette is the picture's, whatever it sets. A screen
    /// moved takes its hook.
    void on_horizontal_retrace(retrace_hook hook);

    /// Scans the screen out to the picture, then shows it over @p viewport as the display
    /// fills it. @throws std::logic_error on a screen moved from.
    void present(const neutrino::rect& viewport);

private:
    screen(const display& d, neutrino::indexed_canvas canvas);
    void scan_out();

    display m_display;
    std::vector <std::uint8_t> m_pixels;
    neutrino::indexed_canvas m_canvas;
    int m_row_scanlines;                    // the scanlines a row is shown on
    int m_start_address = 0;                // the pixel of memory the display starts at
    int m_line_compare = 1023;              // the split starts on the scanline after it
    int m_offset;                           // the pixels from a row's first to the next's
    retrace_hook m_retrace;
};

} // namespace demoscene
