//
// Daniel Vollmer's maps: Read4096's texture, its rows copied down and round the segment, and the
// environment map in its segment.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <pictures/vollmer_maps.hh>

using namespace demoscene;

namespace {

/// A texture file of @p size bytes, 118 to 127.
std::vector <std::uint8_t> texture_file(std::size_t size = 4096) {
    std::vector <std::uint8_t> f(size);
    for (std::size_t i = 0; i < size; ++i) {
        f[i] = static_cast <std::uint8_t>(118 + i * 7 % 10);
    }
    return f;
}

std::uint8_t texel(const std::vector <std::uint8_t>& file, std::size_t i) {
    return static_cast <std::uint8_t>(file[i] - 118);
}

} // namespace

TEST_SUITE("demoscene::lib::vollmer_maps") {
    TEST_CASE("the texture's 2047 bytes, less 118, are doubled across and each file row shows on four") {
        const std::vector <std::uint8_t> file = texture_file();
        const std::vector <std::uint8_t> map = read_vollmer_texture(file);
        REQUIRE(map.size() == 65536);
        CHECK(map[2 * 256 + 2] == texel(file, 1));
        CHECK(map[2 * 256 + 3] == texel(file, 1));
        CHECK(map[2 * 256 + 0] == texel(file, 0));
        CHECK(map[3 * 256 + 127] == texel(file, 63));
        CHECK(map[3 * 256 + 128] == 0);
        CHECK(map[4 * 256 + 0] == texel(file, 64));
        CHECK(map[7 * 256 + 4] == texel(file, 66));
        // the 32nd row has the 63 bytes left; its last texel is the row above's
        CHECK(map[124 * 256 + 124] == texel(file, 2046));
        CHECK(map[124 * 256 + 126] == texel(file, 1983));
    }

    TEST_CASE("the texture's copies go on past the file and round the segment's end onto its first two rows") {
        const std::vector <std::uint8_t> map = read_vollmer_texture(texture_file());
        for (const std::size_t row : {std::size_t{0}, std::size_t{1}, std::size_t{200}, std::size_t{255}}) {
            CAPTURE(row);
            for (std::size_t column = 0; column < 128; ++column) {
                CHECK(map[row * 256 + column] == map[124 * 256 + column]);
            }
        }
        CHECK(map[2 * 256 + 0] != map[124 * 256 + 0]);
    }

    TEST_CASE("the environment map is the file at the segment's start, the rest 0") {
        std::vector <std::uint8_t> file(32768);
        for (std::size_t i = 0; i < file.size(); ++i) {
            file[i] = static_cast <std::uint8_t>(i % 127 + 1);
        }
        const std::vector <std::uint8_t> map = read_vollmer_environment(file);
        REQUIRE(map.size() == 65536);
        CHECK(map[0] == 1);
        CHECK(map[32767] == file[32767]);
        CHECK(map[32768] == 0);
        CHECK(map[65535] == 0);
    }

    TEST_CASE("a texture under 4096 bytes or an environment of other than 32768 throws") {
        CHECK_THROWS_AS(static_cast <void>(read_vollmer_texture(texture_file(4095))), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(read_vollmer_environment(std::vector <std::uint8_t>(32767))),
                        std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(read_vollmer_environment(std::vector <std::uint8_t>(65536))),
                        std::runtime_error);
    }
}
