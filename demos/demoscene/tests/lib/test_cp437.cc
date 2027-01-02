//
// Code Page 437: the character each byte shows, and text from UTF-8 into its bytes and back.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <string>

#include <text/cp437.hh>

TEST_SUITE("demoscene::lib::cp437") {
    TEST_CASE("each byte shows its character: ASCII, the PC's pictures, its letters and its box drawing") {
        CHECK(demoscene::from_cp437(std::uint8_t{0x00}) == U'\0');
        CHECK(demoscene::from_cp437(std::uint8_t{0x01}) == U'\u263A'); // the smiley
        CHECK(demoscene::from_cp437(std::uint8_t{0x0A}) == U'\u25D9'); // a picture, not a line feed
        CHECK(demoscene::from_cp437(std::uint8_t{'A'}) == U'A');
        CHECK(demoscene::from_cp437(std::uint8_t{0x7F}) == U'\u2302'); // the house
        CHECK(demoscene::from_cp437(std::uint8_t{0x82}) == U'\u00E9'); // e acute
        CHECK(demoscene::from_cp437(std::uint8_t{0xB0}) == U'\u2591'); // light shade
        CHECK(demoscene::from_cp437(std::uint8_t{0xFF}) == U'\u00A0'); // no-break space
        for (int b = 1; b < 256; ++b) {
            CAPTURE(b);
            // Every byte comes back from its character: no two show one
            const std::string byte(1, static_cast <char>(b));
            CHECK(demoscene::to_cp437(demoscene::from_cp437(byte)) == byte);
        }
    }

    TEST_CASE("CP437 text becomes UTF-8: one, two and three bytes a character") {
        CHECK(demoscene::from_cp437("A\x82\xDB\x01") == "A\u00E9\u2588\u263A");
        CHECK(demoscene::from_cp437("") == "");
    }

    TEST_CASE("UTF-8 becomes CP437, '?' for what it lacks and for each broken sequence") {
        CHECK(demoscene::to_cp437("A \u2588\u2580\u2584\u00e9\u263a") == std::string("A \xDB\xDF\xDC\x82\x01"));
        CHECK(demoscene::to_cp437("\u20ac") == "?");
        CHECK(demoscene::to_cp437("\x80" "A") == "?A");             // a stray continuation byte
        CHECK(demoscene::to_cp437("\x80\x80") == "??");
        CHECK(demoscene::to_cp437("\xC1\xBF") == "??");             // never a lead: an overlong 0x7F
        CHECK(demoscene::to_cp437("\xC3" "A") == "?A");             // a sequence cut short
        CHECK(demoscene::to_cp437("\xE2\x96" "A\xE2\x96") == "?A?");
        CHECK(demoscene::to_cp437("\xC0\xFF" "A") == "??A");        // bytes no sequence starts with
    }
}
