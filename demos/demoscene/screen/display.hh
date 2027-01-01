#pragma once

// The displays the ported programs ran on: each one's screen, how it is scanned out, its
// retraces a second and the palette it starts with.

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>

#include <euler/coordinates/point2.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace demoscene {

/// Mode 13h's screen: 320x200 pixels in 256 colours. The gallery's own effects draw on a canvas
/// of its size too.
inline constexpr int screen_width = 320;
inline constexpr int screen_height = 200;
inline constexpr int screen_pixel_count = screen_width * screen_height;
inline constexpr neutrino::dim screen_size{screen_width, screen_height};
/// The screen's centre, (160, 100).
inline constexpr euler::point2 <float> screen_centre{screen_width / 2.0f, screen_height / 2.0f};

/**
 * @brief A DAC entry's red, green and blue as a program writes them to the VGA's DAC: 6 bits
 *        each, 0 to 63.
 *
 * The DAC keeps the low 6 bits of each byte written to its data port, so a component made from
 * a larger number keeps its low 6 bits: 64 is 0 again.
 */
struct dac_color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    constexpr dac_color() noexcept = default;
    /// The low 6 bits of @p red, @p green and @p blue.
    constexpr dac_color(int red, int green, int blue) noexcept
        : r(static_cast <std::uint8_t>(red & 0x3f)),
          g(static_cast <std::uint8_t>(green & 0x3f)),
          b(static_cast <std::uint8_t>(blue & 0x3f)) {}

    friend constexpr bool operator==(const dac_color&, const dac_color&) noexcept = default;
};

/// The 256 entries of a DAC.
using dac_palette = std::array <dac_color, 256>;

/// The DAC entry read back from @p c: its components' top 6 bits, from_vga6() undone. On either
/// scale it is the dac_color an entry was set from, so a program reads back what it wrote, as it
/// read the DAC.
[[nodiscard]] constexpr dac_color to_dac_color(const neutrino::color& c) noexcept {
    return {c.r >> 2, c.g >> 2, c.b >> 2};
}

/// A picture's 256 colours as DAC entries, to_dac_color() of each, as a program shifted a
/// picture's palette down to the DAC's 6 bits.
[[nodiscard]] constexpr dac_palette to_dac_colors(
    const std::array <neutrino::color, 256>& colors) noexcept {
    dac_palette entries{};
    for (std::size_t i = 0; i < entries.size(); ++i) {
        entries[i] = to_dac_color(colors[i]);
    }
    return entries;
}

/// The 256 entries of a 6-bit palette file, as a program read one into the DAC: three bytes an
/// entry, red, green and blue, each 0 to 63.
/// @throws std::runtime_error for other than 768 bytes, or a byte above 63.
[[nodiscard]] constexpr dac_palette read_dac_palette(std::span <const std::uint8_t> bytes) {
    if (bytes.size() != 768) {
        throw std::runtime_error("read_dac_palette: a 6-bit palette is 768 bytes");
    }
    dac_palette entries{};
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const std::uint8_t r = bytes[3 * i];
        const std::uint8_t g = bytes[3 * i + 1];
        const std::uint8_t b = bytes[3 * i + 2];
        if (r > 63 || g > 63 || b > 63) {
            throw std::runtime_error("read_dac_palette: a component above 63");
        }
        entries[i] = {r, g, b};
    }
    return entries;
}

/// How a display shows a DAC entry's 6 bits a component as the 8 of a colour.
enum class dac_scale : std::uint8_t {
    vga,                                    ///< the top 2 bits repeated below: 63 is 255, as from_vga6()
    shifted,                                ///< shifted up by 2: 63 is 252, as RETRO's programs set 6-bit palettes
};

/// The palette a display starts with.
enum class start_palette : std::uint8_t {
    bios,                                   ///< the VGA BIOS's for mode 13h, neutrino::vga_palette()
    black,                                  ///< every entry black
    framework,                              ///< the one oldskewlish's x86 framework sets in SetVGAMode
};

/// How a screen fills the viewport it is shown in.
enum class screen_fit : std::uint8_t {
    stretch,                                ///< over all of it, as a monitor shows a mode
    aspect_4_3,                             ///< at 4:3, as large as it holds, in its middle
};

/**
 * @brief A display a program ran on: its screen of palette indices, the picture the screen is
 *        scanned out to, its vertical retraces a second, and the palette it starts with.
 *
 * The screen is size.width pixels a row and size.height rows, row after row. It is scanned out
 * to a picture of shown.width by shown.height pixels: a screen pixel is shown.width / size.width
 * of the picture's pixels across, and each of the picture's rows stands for scanlines /
 * shown.height of the display's scanlines. Each screen row is shown on max_scan_line + 1
 * scanlines, from the first: the CRTC's maximum scan line register, as the mode sets it. The
 * pixels past the end of memory show entry 0. A display may hold more rows than its scanlines
 * show; the screen's start address and line compare choose which.
 */
struct display {
    neutrino::dim size;                     ///< the screen: pixels a row, and rows
    neutrino::dim shown;                    ///< the picture the screen is scanned out to
    int scanlines;                          ///< the scanlines the picture's rows stand for
    int max_scan_line;                      ///< a screen row is shown on this + 1 scanlines
    int per_second;                         ///< vertical retraces a second
    start_palette palette;                  ///< the palette it starts with
    dac_scale scale;                        ///< how its 6-bit DAC values show
    screen_fit fit;                         ///< how it fills the viewport
};

/// VGA mode 13h as the BIOS sets it: 320x200 in 256 colours, each row on two of the 400
/// scanlines, 70 retraces a second, the BIOS's palette.
inline constexpr display mode_13h{
    screen_size, screen_size, 400, 1, 70, start_palette::bios, dac_scale::vga, screen_fit::stretch};

/// Mode 13h unchained, its map mask on all four planes: a byte written lights four pixels side by
/// side, so a row is 80 cells. Memory holds 400 rows, a row for each scanline once the program
/// sets the maximum scan line to 0; it starts as mode 13h's, 1, two scanlines a row.
inline constexpr display unchained_80x400{
    {80, 400}, {320, 400}, 400, 1, 70, start_palette::bios, dac_scale::vga, screen_fit::stretch};

/// Mode 13h unchained, its map mask on one plane at a time: each pixel its own, the four planes'
/// bytes side by side, so a row is 320 pixels and a CRTC address four of them. Memory holds 800
/// rows, twice what the 400 scanlines show once the program sets the maximum scan line to 0; it
/// starts as mode 13h's, 1.
inline constexpr display unchained_320x800{
    {320, 800}, {320, 400}, 400, 1, 70, start_palette::bios, dac_scale::vga, screen_fit::stretch};

/// Mode X: the VGA unchained at 320x240, each row on two of the 480 scanlines, 60 retraces a
/// second, the BIOS's palette as mode 13h leaves it. Each pixel is its own, the four planes'
/// bytes side by side, so a row is 320 pixels and a CRTC address four of them. Memory holds 819
/// rows, as many whole rows as the VGA's 256 KB hold: three pages of 240 rows and part of a fourth.
inline constexpr display mode_x{
    {320, 819}, {320, 240}, 480, 1, 60, start_palette::bios, dac_scale::vga, screen_fit::stretch};

/// Mode Q: mode 13h's timing tweaked to 256x256, a row a scanline.
inline constexpr display mode_q{
    {256, 256}, {256, 256}, 256, 0, 70, start_palette::bios, dac_scale::vga, screen_fit::stretch};

/// The VGA's 640x480 in 256 colours (the BGI's SVGA256 driver), 60 retraces a second, as the VGA
/// shows 480 lines.
inline constexpr display vga_640x480{
    {640, 480}, {640, 480}, 480, 0, 60, start_palette::bios, dac_scale::vga, screen_fit::stretch};

/// Johan Gardhage's RETRO library: 320x240 at 4:3 on a 60 Hz display, all black until the
/// program sets its colours.
inline constexpr display window_320x240{
    {320, 240}, {320, 240}, 240, 0, 60, start_palette::black, dac_scale::shifted, screen_fit::aspect_4_3};

/// Pierre-Jean Turpeau's x86 framework (oldskewlish x86/x.h): mode 13h under MS-DOS, as mode_13h
/// scans it out, with the palette its SetVGAMode sets.
inline constexpr display mode_13h_framework{
    screen_size, screen_size, 400, 1, 70, start_palette::framework, dac_scale::vga, screen_fit::stretch};

/// Pierre-Jean Turpeau's older x framework (oldskewlish x/x.h): 320x200 in an SDL window, a
/// display's 60 frames a second, the same palette as the x86 framework's.
inline constexpr display window_320x200{
    screen_size, screen_size, 200, 0, 60, start_palette::framework, dac_scale::vga, screen_fit::stretch};

} // namespace demoscene
