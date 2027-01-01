#pragma once

#include "../screen/display.hh"

#include <array>
#include <cstdint>
#include <span>

namespace demoscene::explorer_logo_small {

/// The logo's width and height: 102 by 32 pixels.
inline constexpr int width = 102;
inline constexpr int height = 32;

/// The logo's palette indices, row by row, as Bas's EFFECT programs declare them: 102 times 32,
/// and the one more their declaration's range holds.
[[nodiscard]] const std::array <std::uint8_t, width * height + 1>& pixels() noexcept;
/// The programs' 256 DAC entries.
[[nodiscard]] const dac_palette& palette() noexcept;

/// The programs' PutPicture, the logo put on the 320-wide @p screen at (@p left, @p top) as their
/// loop puts it: each row's columns 1 to 102 on the screen's left + 1 to left + 102, so a row ends
/// with the first pixel of the next and the last with the one more. Clipped to the screen.
void put(std::span <std::uint8_t> screen, int left, int top);

} // namespace demoscene::explorer_logo_small
