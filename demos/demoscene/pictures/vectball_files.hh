#pragma once

#include "picture.hh"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

/**
 * The files of Maple Leaf's VECTBALL (Gruian Radu, 1996-97), each number in them a 16-bit
 * Integer, low byte first: its forms, its balls' bitmaps and its logo.
 */
namespace demoscene::vectball {

/// A form's balls.
inline constexpr int ball_count = 48;
/// A ball file's sizes of the ball, small to large.
inline constexpr int ball_sizes = 11;
/// Each size's bitmap is ball_side pixels square, with black about the ball.
inline constexpr int ball_side = 16;

/// A ball of a form: its place.
struct ball {
    int x = 0;
    int y = 0;
    int z = 0;
};

/// A form: its balls' places.
using form = std::array <ball, ball_count>;

/// A form file (.BAL): its count of balls, 48, then each ball's x, y and z.
/// @throws std::runtime_error for a file of another size or count.
[[nodiscard]] form read_form(std::span <const std::uint8_t> file);

/// A ball file (.TAB): the ball's 11 sizes, each XMODE's bitmap, its width and height, 16 and
/// 16, then its pixels. The pixels of the 11, one bitmap after another.
/// @throws std::runtime_error for a file of another size, or a bitmap not 16x16.
[[nodiscard]] std::vector <std::uint8_t> read_balls(std::span <const std::uint8_t> file);

/// ML.BTM, the logo: its width and height, then its pixels row by row. The picture of its
/// columns in whole groups of four, as XMODE draws a bitmap: 92 of the logo's 93. Its palette is
/// black: the file has none, and the program shows it in BALLS.PAL's colours.
/// @throws std::runtime_error for a file whose pixels are not its size.
[[nodiscard]] picture read_logo(std::span <const std::uint8_t> file);

} // namespace demoscene::vectball
