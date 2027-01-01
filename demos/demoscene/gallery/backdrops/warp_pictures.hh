#pragma once

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/font.hh>

#include <cstdint>
#include <span>

/**
 * The still pictures image_warp bends, and the palette they are drawn in.
 */
namespace demoscene {

enum class warp_picture { copper_title, floor_under_sky, grid, count };

/// The pictures' palette, four banks of 64: black to amber, dark blue to pale cyan, purple to
/// magenta, black to white.
void set_warp_palette(neutrino::indexed_canvas& canvas);

/**
 * @brief The three pictures: the title "NEUTRINO" over "DEMOSCENE", in the BIOS font at three
 *        times its size, each line over its shadow, on copper bands; a sky over a checkered floor
 *        in perspective; and lines 20 pixels apart with a dot where every third of them cross.
 */
class warp_pictures {
public:
    /// @throws std::runtime_error when the application is not ready: the titles are drawn in its
    ///         BIOS font.
    warp_pictures();

    /// @p which drawn into @p picture, a screen's entries row after row.
    /// @throws std::invalid_argument when @p picture is not a screen's entries.
    void draw(warp_picture which, std::span <std::uint8_t> picture) const;

private:
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    neutrino::bitmask m_title;
    neutrino::bitmask m_subtitle;
};

} // namespace demoscene
