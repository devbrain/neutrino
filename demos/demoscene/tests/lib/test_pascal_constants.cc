//
// The typed constants of a Turbo Pascal source: the bytes of an array, decimal and hexadecimal.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include <pictures/pascal_constants.hh>

TEST_SUITE("demoscene::lib::pascal_constants") {
    TEST_CASE("pascal_bytes reads a typed constant's bytes, decimal and $-hexadecimal, past comments in braces") {
        const auto bytes = [](std::string_view text) {
            return std::span(reinterpret_cast <const std::uint8_t*>(text.data()), text.size());
        };
        constexpr std::string_view source =
            "const\n  picture : array[0..3] of byte = (\n  1, $0A, {9, 8} 255,\n  $fF);\n"
            "  spic:array[0..1] of byte=(2,3);\n  pic2 : byte = 4;\n";
        CHECK(demoscene::pascal_bytes(bytes(source), "picture") == std::vector <std::uint8_t>{1, 10, 255, 255});
        CHECK(demoscene::pascal_bytes(bytes(source), "spic") == std::vector <std::uint8_t>{2, 3});
        // within another name, or not before a colon: not the constant
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes(source), "pic"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : byte = 4;"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, 256);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1 2);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1,,2);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = ();"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, 2"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, {2"), "a"), std::runtime_error);
    }
}
