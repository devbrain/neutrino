//
// Created by igor on 27/10/2026.
//

#pragma once

/**
 * @file palette.hh
 * @brief Colour palettes for indexed images, and loading them from raw bytes.
 */

#include <cstdint>
#include <span>

#include <neutrino/video/color.hh>
#include <neutrino/neutrino_export.h>
#include <sdlpp/video/palette.hh>

namespace neutrino {
    /**
     * @brief An indexed image's colour table (up to 256 entries).
     *
     * The sdlpp type itself, so it attaches to an indexed @c image with no conversion.
     */
    using palette = sdlpp::palette; // sdlpp-ok: alias

    /**
     * @brief How a raw palette stores each entry. Both use three bytes per entry, in R, G, B order.
     */
    enum class palette_encoding {
        vga6, ///< 6 bits per channel (0..63), as VGA DAC dumps store them; scaled to 0..255.
        rgb8  ///< 8 bits per channel (0..255), stored as-is.
    };

    /**
     * @brief Build a palette from a headerless table of RGB triples.
     *
     * Every entry is opaque. The entry count is @c bytes.size() / 3.
     *
     * @param bytes The raw table: a non-empty multiple of 3 bytes, at most 256 entries.
     * @param enc   How each channel is stored.
     * @return The palette.
     * @throws std::runtime_error if @p bytes is empty, not a multiple of 3, or longer than
     *         256 entries, or if a @c vga6 channel exceeds 63.
     */
    [[nodiscard]] NEUTRINO_EXPORT palette load_palette(std::span <const std::uint8_t> bytes, palette_encoding enc);

    /**
     * @brief The colour of a VGA DAC register's three 6-bit channels (0..63), as @c vga6
     *        stores them: each scaled to 0..255 as @ref load_palette scales it, so 63 is 255.
     *
     * Opaque. For a palette entry written as a DOS program wrote the DAC:
     * @code
     * c.set_palette_color(i, from_vga6(i, 0, 0));   // black to red over entries 0..63
     * @endcode
     *
     * @throws std::runtime_error if a channel exceeds 63.
     */
    [[nodiscard]] NEUTRINO_EXPORT color from_vga6(std::uint8_t r, std::uint8_t g, std::uint8_t b);

    /**
     * @brief The EGA's 16 default colours, which are also CGA's 16 text colours: black, blue,
     *        green, cyan, red, magenta, brown, light gray, then the bright eight from dark gray
     *        to white.
     *
     * A new palette each call; every entry is opaque.
     *
     * @throws std::runtime_error if SDL cannot make the palette.
     */
    [[nodiscard]] NEUTRINO_EXPORT palette ega_palette();

    /**
     * @brief The three colour sets of CGA's 4-colour graphics mode, named by their colours.
     */
    enum class cga_set {
        green_red_brown,    ///< Green, red, brown; bright: light green, light red, yellow.
        cyan_magenta_white, ///< Cyan, magenta, light gray; bright: light cyan, light magenta, white.
        cyan_red_white      ///< Mode 5's set. Cyan, red, light gray; bright: light cyan, light red, white.
    };

    /**
     * @brief A palette of CGA's 4-colour graphics mode: entry 0 is the background, entries 1 to
     *        3 the colours of @p set.
     *
     * A new palette each call; every entry is opaque.
     *
     * @param set Which three colours.
     * @param bright The set's bright colours: the CGA's intensity bit.
     * @param background The background, an index into @ref ega_palette's 16 colours.
     * @throws std::runtime_error when @p background is 16 or more, or if SDL cannot make the
     *         palette.
     */
    [[nodiscard]] NEUTRINO_EXPORT palette cga_palette(cga_set set, bool bright = false, std::uint8_t background = 0);

    /**
     * @brief The 256 colours the VGA BIOS sets for mode 13h.
     *
     * Entries 0 to 15 are @ref ega_palette's colours, 16 to 31 a gray ramp from black to white,
     * 32 to 247 nine runs of 24 hues (high, medium and low intensity, each at high, medium and
     * low saturation, going round from blue through red, yellow, green and cyan), and 248 to 255
     * black. A new palette each call; every entry is opaque.
     *
     * @throws std::runtime_error if SDL cannot make the palette.
     */
    [[nodiscard]] NEUTRINO_EXPORT palette vga_palette();
}
