#pragma once

#include "../../text/text_mode_canvas.hh"

namespace demoscene {

// What Bas van Gaalen's text-mode scrollers do to their screen.

/// Moves memory row @p row of @p screen @p cells to the left; its last @p cells cells keep theirs.
/// @throws std::out_of_range for a row not wholly in memory.
/// @throws std::invalid_argument for @p cells outside 0 to a row's columns.
void shift_left(text_mode_canvas& screen, int row, int cells);

} // namespace demoscene
