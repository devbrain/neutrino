#pragma once

#include "display.hh"
#include "../geometry/fixed_math.hh"

#include <array>
#include <cstdint>

/**
 * The colours and lights of Michael Abrash's X-Sharp (COLOR.C, INITPAL.C and LIGHTING.C): a colour
 * in the RGB cube, lit by intensities in 16.16 and shown through a palette of the 64 mixes 2-2-2
 * and 64 levels of each pure primary.
 */
namespace demoscene {

/// ModelColor: red, green and blue, 0 to 255.
struct xsharp_color {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};

/// ModelIntensity: how much of red, green and blue a light gives, in 16.16, 1 being all.
struct xsharp_intensity {
    std::int32_t red = 0;
    std::int32_t green = 0;
    std::int32_t blue = 0;
};

/// A spotlight, far away, its rays parallel: whether it is on, the way back to it in view space
/// as xsharp_spot_direction() gives it (SpotDirectionView), and its intensity.
struct xsharp_spotlight {
    bool on = false;
    fixed_vector towards{};
    xsharp_intensity strength{};
};

/// The lights the faces are lit by: the ambient light, where it is on, and three spotlights.
struct xsharp_lights {
    bool ambient_on = false;                        ///< AmbientOn
    xsharp_intensity ambient{};                     ///< AmbientIntensity
    std::array <xsharp_spotlight, 3> spots{};
};

/// ModelColorToColorIndex: a pure blue, green or red at its own 64 entries, the top 6 bits of its
/// component counted; every other colour at its components' top 2 bits, as 2-2-2. Black is the
/// blues' first.
[[nodiscard]] std::uint8_t xsharp_color_index(const xsharp_color& c) noexcept;

/// IntensityAdjustColor: each component of @p c times its intensity in @p by, as
/// fixed_multiply_rounded() multiplies, held to 255; a product below 0 keeps its low 8 bits.
[[nodiscard]] xsharp_color xsharp_lit(const xsharp_color& c, const xsharp_intensity& by) noexcept;

/// InitializePalette: entry (red << 4) + (green << 2) + blue of the first 64 each component at one
/// of four levels, then 64 levels each of pure red, green and blue, gamma-corrected for 2.3.
[[nodiscard]] std::array <dac_color, 256> xsharp_palette() noexcept;

} // namespace demoscene
