#pragma once

#include "screen.hh"
#include "../runtime/oldskewlish_timeline.hh"

#include <neutrino/video/color.hh>

#include <euler/vector/vector.hh>

#include <array>
#include <cstdint>
#include <vector>

/**
 * The palettes of Pierre-Jean Turpeau's oldskewlish framework (x86/core.h, extras.h and
 * timeline.h) that the ported samples use: its colours, its lerp, its gradients and its fades.
 */
namespace demoscene::oldskewlish_color {

/// The colour 0xRRGGBB names, as SetColorPalette sets an entry from it.
[[nodiscard]] constexpr neutrino::color to_color(std::uint32_t rgb) noexcept {
    return {static_cast <std::uint8_t>(rgb >> 16), static_cast <std::uint8_t>(rgb >> 8),
            static_cast <std::uint8_t>(rgb)};
}

/// IntLerp: @p from + (@p to - @p from)·@p ratio, worked out in floats, its fraction dropped.
[[nodiscard]] int int_lerp(int from, int to, float ratio) noexcept;

/**
 * LightingGradientPalette: entries @p from_index to @p to_index lit as by a light: at t, 0 to 1
 * over them (0 for one entry), d = sin(t·π/2), and the colour is ambient + diffuse·d +
 * specular·d^shininess, each component held to 1, scaled to 255 and its fraction dropped; one
 * below 0 wraps to the top, as the original's conversion did on x86. The colours from
 * @p from_index on.
 */
[[nodiscard]] std::vector <neutrino::color> lighting_gradient(int from_index, int to_index, const euler::vec3f& ambient,
                                                              const euler::vec3f& diffuse, const euler::vec3f& specular,
                                                              float shininess);

/**
 * TrigonometricGradientPalette: entries @p from_index to @p to_index from cosines: at t, 0 to 1
 * over them (0 for one entry), each component is 255·(bias + scale·cos(2π·(oscillations·t +
 * phase))), from @p params' bias, scale, oscillations and phase, its fraction dropped; one
 * outside 0 to 255 wraps, as the original's conversion did on x86. The colours from
 * @p from_index on.
 */
[[nodiscard]] std::vector <neutrino::color> trigonometric_gradient(int from_index, int to_index,
                                                                   const std::array <euler::vec3f, 4>& params);

/**
 * LinearGradientPalette: entries @p from_index to @p to_index from @p from_rgb to @p to_rgb,
 * 0xRRGGBB, the two ends swapped where @p to_index is the lower. Each component of entry i is
 * int_lerp(from, to, r), r = (i - from_index)·(1 / (to_index - from_index)) in floats. The
 * colours from the lower index on; none where an index is outside 0 to 255 or the two are the
 * same, as the framework then leaves the palette as it is.
 */
[[nodiscard]] std::vector <neutrino::color> linear_gradient(int from_index, std::uint32_t from_rgb, int to_index,
                                                            std::uint32_t to_rgb);

/// A palette of the framework's 256 colours.
using palette = std::array <neutrino::color, 256>;

/**
 * FadePalette: each of the 256 colours @p factor of the way from @p from's to @p to's, each
 * component int_lerp(from, to, factor) kept to its low 8 bits, as the framework's conversion
 * keeps them.
 */
[[nodiscard]] palette fade_palette_lerp(const palette& from, const palette& to, float factor);

/// FadePaletteTime: while @p time is in the @p duration milliseconds from @p start, @p s's
/// palette fade_palette_lerp() of the way from @p from to @p to that it is through them.
/// @throws std::invalid_argument for a @p duration of 0.
void fade_palette_time(screen& s, const oldskewlish_timeline& time, std::uint32_t start, std::uint32_t duration,
                       const palette& from, const palette& to);

} // namespace demoscene::oldskewlish_color
