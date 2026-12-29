#pragma once

#include "../screen/display.hh"

#include <array>
#include <cstdint>

namespace demoscene::bas_logo {

/// The logo's width and height: 102 by 32 pixels.
inline constexpr int width = 102;
inline constexpr int height = 32;

/// The logo's palette indices, row by row, as Bas's EFFECT programs declare them: 102 times 32,
/// and the one more their declaration's range holds.
[[nodiscard]] const std::array <std::uint8_t, width * height + 1>& pixels() noexcept;
/// The programs' 256 DAC entries.
[[nodiscard]] const std::array <dac_color, 256>& palette() noexcept;

} // namespace demoscene::bas_logo
