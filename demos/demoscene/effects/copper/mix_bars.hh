#pragma once

#include "../../screen/display.hh"

#include <cstdint>
#include <span>

namespace demoscene {

/// How Bas van Gaalen's colour-mix copper bars are drawn: each rises from 0 by @ref rise a line
/// for @ref half lines, then falls from 63 by as much.
struct mix_bars_params {
    int half = 64;                          ///< lines of each half of a bar
    int rise = 1;                           ///< the step from line to line
};

/**
 * Bas van Gaalen's colour-mix copper bars, drawn into his programs' table of a red, a green and a
 * blue byte a line: bar n of @p places, from 0, goes down from line tops[place] in channel
 * n mod 3, where it is written over what the table held; then each place moves on, to
 * 1 + place mod 255.
 * @throws std::out_of_range for a bar past the table's end, or a place past the sine's.
 */
void draw_mix_bars(std::span <std::uint8_t> table, std::span <const int, 256> tops, std::span <int> places,
                   const mix_bars_params& params);

/// The lines of @p table, a red, a green and a blue byte each, into @p lines, as many as both have.
void show_mix_table(std::span <const std::uint8_t> table, std::span <dac_color> lines) noexcept;

} // namespace demoscene
