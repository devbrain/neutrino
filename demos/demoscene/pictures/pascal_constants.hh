#pragma once

// The typed constants of a Turbo Pascal source, as programs that include their pictures
// declare them.

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

/// The values of the typed constant @p name, an array of bytes, in the Pascal source @p source:
/// the decimal or $-hexadecimal numbers listed between the parentheses after its '=', comments
/// in braces left out.
/// @throws std::runtime_error for a source with no such constant, or whose list holds something
///         other than bytes and commas.
[[nodiscard]] std::vector <std::uint8_t> pascal_bytes(std::span <const std::uint8_t> source, std::string_view name);

} // namespace demoscene
