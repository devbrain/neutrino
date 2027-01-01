#pragma once

// Palettes several ported programs set the same way, and the colours, lerp, gradients and fades
// of Pierre-Jean Turpeau's framework.

#include "display.hh"
#include "screen.hh"
#include "../runtime/millisecond_timeline.hh"

#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>

#include <euler/vector/vector.hh>

#include <array>
#include <concepts>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace demoscene {

/**
 * The plasmas' palette: two ramps of 64 DAC entries, each mirrored. For x from 0 to 63, entries
 * x and 127 - x get @p first(x), then entries 127 + x and 254 - x get @p second(x), so entry 127
 * ends as second(0). Entry 255 is left as it is.
 */
template <typename First, typename Second>
    requires std::convertible_to <std::invoke_result_t <First&, int>, dac_color> &&
             std::convertible_to <std::invoke_result_t <Second&, int>, dac_color>
void set_mirrored_ramps(screen& s, First first, Second second) {
    for (int x = 0; x <= 63; ++x) {
        const dac_color rising = first(x);
        const dac_color falling = second(x);
        s.set_palette_color(x, rising);
        s.set_palette_color(127 - x, rising);
        s.set_palette_color(127 + x, falling);
        s.set_palette_color(254 - x, falling);
    }
}

/**
 * Gardhage's fire gradient: @p count colours from the 6-bit @p from towards @p to. Colour k has
 * each component (from + (to - from)·(k / count))·4, worked out in floats in that order, k / count
 * first, and its fraction dropped, so the last colour is a step short of @p to.
 * @throws std::invalid_argument for a negative @p count.
 */
[[nodiscard]] std::vector <neutrino::color> truncated_gradient(int count, dac_color from, dac_color to);

/// 256 greys from black to white: entry i is (i, i, i).
[[nodiscard]] neutrino::palette grey_palette();

// The palettes of Pierre-Jean Turpeau's oldskewlish framework (x86/core.h, extras.h and
// timeline.h) that its ported samples use: its colours, its lerp, its gradients and its fades.

/// The colour 0xRRGGBB names, as SetColorPalette sets an entry from it.
[[nodiscard]] constexpr neutrino::color hex_color(std::uint32_t rgb) noexcept {
    return {static_cast <std::uint8_t>(rgb >> 16), static_cast <std::uint8_t>(rgb >> 8),
            static_cast <std::uint8_t>(rgb)};
}

/// IntLerp: @p from + (@p to - @p from)·@p ratio, worked out in floats, its fraction dropped.
[[nodiscard]] int lerp_truncated(int from, int to, float ratio) noexcept;

/**
 * LightingGradientPalette: entries @p from_index to @p to_index lit as by a light: at t, 0 to 1
 * over them (0 for one entry), d = sin(t·π/2), and the colour is ambient + diffuse·d +
 * specular·d^shininess, each component held to 1, scaled to 255 and its fraction dropped; one
 * below 0 wraps to the top, as the original's conversion did on x86. The colours from
 * @p from_index on.
 */
[[nodiscard]] std::vector <neutrino::color> lit_gradient(int from_index, int to_index, const euler::vec3f& ambient,
                                                         const euler::vec3f& diffuse, const euler::vec3f& specular,
                                                         float shininess);

/**
 * TrigonometricGradientPalette: entries @p from_index to @p to_index from cosines: at t, 0 to 1
 * over them (0 for one entry), each component is 255·(bias + scale·cos(2π·(oscillations·t +
 * phase))), from @p params' bias, scale, oscillations and phase, its fraction dropped; one
 * outside 0 to 255 wraps, as the original's conversion did on x86. The colours from
 * @p from_index on.
 */
[[nodiscard]] std::vector <neutrino::color> cosine_gradient(int from_index, int to_index,
                                                            const std::array <euler::vec3f, 4>& params);

/**
 * LinearGradientPalette: entries @p from_index to @p to_index from @p from_rgb to @p to_rgb,
 * 0xRRGGBB, the two ends swapped where @p to_index is the lower. Each component of entry i is
 * lerp_truncated(from, to, r), r = (i - from_index)·(1 / (to_index - from_index)) in floats. The
 * colours from the lower index on; none where an index is outside 0 to 255 or the two are the
 * same, as the framework then leaves the palette as it is.
 */
[[nodiscard]] std::vector <neutrino::color> linear_gradient(int from_index, std::uint32_t from_rgb, int to_index,
                                                            std::uint32_t to_rgb);

/// A palette of the framework's 256 colours.
using palette_colors = std::array <neutrino::color, 256>;

/**
 * FadePalette: each of the 256 colours @p factor of the way from @p from's to @p to's, each
 * component lerp_truncated(from, to, factor) kept to its low 8 bits, as the framework's conversion
 * keeps them.
 */
[[nodiscard]] palette_colors fade_palettes(const palette_colors& from, const palette_colors& to, float factor);

/// FadePaletteTime: while @p time is in the @p duration milliseconds from @p start, @p s's
/// palette fade_palettes() of the way from @p from to @p to that it is through them.
/// @throws std::invalid_argument for a @p duration of 0.
void fade_palettes_over_time(screen& s, const millisecond_timeline& time, std::uint32_t start, std::uint32_t duration,
                             const palette_colors& from, const palette_colors& to);

} // namespace demoscene
