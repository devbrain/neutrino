#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

// Daniel Vollmer's texture and environment maps, as TEX, TEX3 and 3D/TEX read them into their
// 64 KB segments, the maps mapped_span_filler reads: a row 256 bytes, at y · 256 + x.

/**
 * @brief Read4096: TEXTURE.002 as TexMap, its first 2047 bytes less 118, each doubled across, 64 a
 *        row, the rows 256 bytes apart.
 *
 * After each row the loop copies its left half down the next five rows, then reads the next into
 * the fourth of them, so each row of the file shows on four. The last copies go past the
 * segment's end and wrap to its start, so the map's first two rows become its last.
 *
 * @throws std::runtime_error for a file under 4096 bytes.
 */
[[nodiscard]] std::vector <std::uint8_t> read_texture_4096(std::span <const std::uint8_t> file);

/// EnvTex: 128X256.RAW's 32768 bytes at the segment's start, the rest 0, which the programs never
/// set: a turned normal whose y is outside −65535 to 65536 reads it, as X and Y do three pixels a
/// cycle, and their reference runs read 0 there.
/// @throws std::runtime_error for a file of other than 32768 bytes.
[[nodiscard]] std::vector <std::uint8_t> read_environment_128x256(std::span <const std::uint8_t> file);

} // namespace demoscene
