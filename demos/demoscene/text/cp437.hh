#pragma once

// Code Page 437, the IBM PC's character set: the character each of its 256 bytes shows, and text
// turned from UTF-8 into its bytes and back.

#include <cstdint>
#include <string>
#include <string_view>

namespace demoscene {

/// The character CP437 byte @p byte shows: 0x00 is blank (U+0000), 0x01-0x1F and 0x7F the PC's
/// pictures (U+263A, ..., U+2302), 0xFF the no-break space.
[[nodiscard]] char32_t from_cp437(std::uint8_t byte) noexcept;

/// @p bytes, CP437, as UTF-8: each byte the character from_cp437() gives it.
[[nodiscard]] std::string from_cp437(std::string_view bytes);

/// @p utf8 as CP437 bytes, a byte for each character; one CP437 lacks is '?'.
[[nodiscard]] std::string to_cp437(std::string_view utf8);

} // namespace demoscene
