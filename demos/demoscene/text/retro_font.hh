#pragma once

#include <cstdint>
#include <span>
#include <string_view>

/**
 * The font of Johan Gardhage's RETRO library (retro-demoeffects, retrofont.h's RETRO_FontData):
 * 8x8 glyphs for the characters 32 (space) to 127, each row a byte whose lowest bit is the
 * leftmost pixel.
 */
namespace demoscene::retro_font {

inline constexpr int glyph_width = 8;
inline constexpr int glyph_height = 8;

/// RETRO_PutString: @p text from (@p x, @p y) in @p color on the library's framebuffer
/// @p buffer, a glyph every 8 pixels to the right, its set bits each put as retro_gfx::put_pixel
/// puts it. The positions wrap past an int's range, as the x86 build's ints do.
/// @throws std::invalid_argument for a character below 32 or past 127, which has no glyph.
void put_string(std::span <std::uint8_t> buffer, std::string_view text, int x, int y, std::uint8_t color);

} // namespace demoscene::retro_font
