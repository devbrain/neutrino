#pragma once

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/font.hh>

#include <cstdint>
#include <span>

/**
 * The scenes pixelate cuts into blocks, each moving with the time, and the palette they are
 * drawn in.
 */
namespace demoscene {

enum class mosaic_scene { copper_title, ring_plasma, ball_over_floor, spiral_glow, count };

/// The scenes' palette: the VGA's 16 default colours (0 to 15), black to red to gold to white
/// (16 to 79), dark blue to sky blue to white (80 to 143), black to pale green (144 to 207) and
/// black to white (208 to 255).
void set_mosaic_palette(neutrino::indexed_canvas& canvas);

/**
 * @brief The four scenes: copper bars under the title "NEUTRINO", over twinkling stars; a plasma
 *        of rings spreading outward, five spokes turning and a diagonal wave; a checker floor
 *        scrolling towards the viewer under a shaded ball and its shadow; and a two-armed spiral
 *        turning round a pulsing glow.
 */
class mosaic_scenes {
public:
    /// @throws std::runtime_error when the application is not ready: the title is drawn in its
    ///         BIOS font.
    mosaic_scenes();

    /// @p which at @p time seconds, drawn whole into @p picture, a screen's entries row after row.
    /// @throws std::invalid_argument when @p picture is not a screen's entries.
    void draw(mosaic_scene which, float time, std::span <std::uint8_t> picture) const;

private:
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    neutrino::bitmask m_title; // the first scene's, "NEUTRINO", 1x
};

} // namespace demoscene
