#pragma once

// Palettes several ported programs set the same way.

#include "display.hh"
#include "screen.hh"

#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>

#include <concepts>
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
[[nodiscard]] std::vector <neutrino::color> retro_gradient(int count, dac_color from, dac_color to);

/// 256 greys from black to white: entry i is (i, i, i).
[[nodiscard]] neutrino::palette grey_palette();

} // namespace demoscene
