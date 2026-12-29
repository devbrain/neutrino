#pragma once

#include "../../text/text_mode_canvas.hh"

#include <cstddef>
#include <string_view>

namespace demoscene {

// What Bas van Gaalen's text-mode scrollers do to their screen and their text.

/// Moves memory row @p row of @p screen @p cells to the left; its last @p cells cells keep theirs.
/// @throws std::out_of_range for a row not wholly in memory.
/// @throws std::invalid_argument for @p cells outside 0 to a row's columns.
void shift_left(text_mode_canvas& screen, int row, int cells);

/// The character of @p text at @p at; @p at moves on to the next, round the text's end.
/// @throws std::invalid_argument for an empty @p text.
/// @throws std::out_of_range for an @p at past its end.
[[nodiscard]] unsigned char next_char(std::string_view text, std::size_t& at);

} // namespace demoscene
