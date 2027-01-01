//
// Daniel Vollmer's objects: the .666 files ReadObj reads, the cube MakeCube makes, their normals,
// the sine tables and SetMatrix, TEX3's wobble, and TransPunkte's and CalcEnvCos's projection.
//
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <geometry/fixed16.hh>
#include <geometry/fixed_point_object.hh>

using namespace demoscene;

namespace {

/// A .666 file: the counts, the check word, the points' coordinates and the faces, their points
/// counted from 1.
std::vector <std::uint8_t> file_of(const std::vector <std::array <std::int32_t, 3>>& points,
                                   const std::vector <std::vector <std::uint16_t>>& faces) {
    std::vector <std::uint8_t> f;
    const auto word = [&f](std::uint16_t w) {
        f.push_back(static_cast <std::uint8_t>(w & 0xFF));
        f.push_back(static_cast <std::uint8_t>(w >> 8));
    };
    const auto points_count = static_cast <std::uint16_t>(points.size());
    const auto faces_count = static_cast <std::uint16_t>(faces.size());
    word(points_count);
    word(faces_count);
    const auto mixed = static_cast <std::uint16_t>(points_count ^ faces_count);
    word(static_cast <std::uint16_t>((mixed >> 8) | (mixed << 8)));
    for (const auto& p : points) {
        for (const std::int32_t c : p) {
            word(static_cast <std::uint16_t>(static_cast <std::uint32_t>(c) & 0xFFFF));
            word(static_cast <std::uint16_t>(static_cast <std::uint32_t>(c) >> 16));
        }
    }
    for (const auto& face : faces) {
        f.push_back(static_cast <std::uint8_t>(face.size()));
        for (std::size_t k = 0; k < 4; ++k) {
            word(k < face.size() ? face[k] : 0);
        }
    }
    return f;
}

constexpr std::int32_t one = 65536;

const std::vector <std::array <std::int32_t, 3>> triangle_points{{0, 0, 0}, {one, 0, 0}, {0, one, 0}};

} // namespace

TEST_SUITE("demoscene::lib::fixed_point_object") {
    TEST_CASE("a .666 file gives its points and faces, the faces' points counted from 0") {
        const fixed_point_object o = read_666_object(file_of(triangle_points, {{1, 2, 3}}));
        REQUIRE(o.points.size() == 3);
        REQUIRE(o.faces.size() == 1);
        CHECK(o.points[1].position == fixed_vector{one, 0, 0});
        CHECK(o.faces[0].corners == 3);
        CHECK(o.faces[0].corner == std::array <std::uint16_t, 4>{0, 1, 2, 0});
        // the cross product of its first corners' differences, then each point's mean of its faces'
        CHECK(o.faces[0].normal == fixed_vector{0, 0, one});
        // over 1 · 65535, so 65537, its length 65536 by fixed_sqrt()
        CHECK(o.points[0].normal == fixed_vector{0, 0, 65537});
    }

    TEST_CASE("a file that is not an object throws") {
        CHECK_THROWS_AS(static_cast <void>(read_666_object(std::vector <std::uint8_t>{3, 0, 1, 0})),
                        std::invalid_argument);
        std::vector <std::uint8_t> f = file_of(triangle_points, {{1, 2, 3}});
        f[5] ^= 1;
        CHECK_THROWS_AS(static_cast <void>(read_666_object(f)), std::invalid_argument);
        f = file_of(triangle_points, {{1, 2, 3}});
        f.pop_back();
        CHECK_THROWS_AS(static_cast <void>(read_666_object(f)), std::invalid_argument);
        // a face of 2 or 5 corners, and corners 0 and 4 of three points
        f = file_of(triangle_points, {{1, 2, 3}});
        f[6 + 36] = 5;
        CHECK_THROWS_AS(static_cast <void>(read_666_object(f)), std::invalid_argument);
        CHECK_THROWS_AS(static_cast <void>(read_666_object(file_of(triangle_points, {{1, 2}}))),
                        std::invalid_argument);
        CHECK_THROWS_AS(static_cast <void>(read_666_object(file_of(triangle_points, {{0, 2, 3}}))),
                        std::invalid_argument);
        CHECK_THROWS_AS(static_cast <void>(read_666_object(file_of(triangle_points, {{1, 2, 4}}))),
                        std::invalid_argument);
    }

    TEST_CASE("a point in no face, or in more than 15, throws as InitArrays failed") {
        std::vector <std::array <std::int32_t, 3>> points = triangle_points;
        points.push_back({one, one, 0});
        CHECK_THROWS_AS(static_cast <void>(read_666_object(file_of(points, {{1, 2, 3}}))),
                        std::invalid_argument);
        std::vector <std::vector <std::uint16_t>> faces(15, {1, 2, 3});
        CHECK_NOTHROW(static_cast <void>(read_666_object(file_of(triangle_points, faces))));
        faces.push_back({1, 2, 3});
        CHECK_THROWS_AS(static_cast <void>(read_666_object(file_of(triangle_points, faces))),
                        std::invalid_argument);
    }

    TEST_CASE("the cube is 24 across, its faces' normals about 9 long, as the squares' sum wraps") {
        const fixed_point_object cube = fixed_point_cube();
        REQUIRE(cube.points.size() == 8);
        REQUIRE(cube.faces.size() == 6);
        CHECK(cube.points[0].position == fixed_vector{-12 * 65535, 12 * 65535, 12 * 65535});
        CHECK(cube.points[7].position == fixed_vector{12 * 65535, -12 * 65535, -12 * 65535});
        CHECK(cube.faces[0].corner == std::array <std::uint16_t, 4>{0, 2, 3, 1});
        CHECK(cube.faces[5].corner == std::array <std::uint16_t, 4>{1, 3, 7, 5});
        CHECK(cube.faces[0].normal == fixed_vector{0, 0, 590879});
        CHECK(cube.faces[4].normal == fixed_vector{-590880, 0, 0});
        // a corner's normal, its three faces' made length 1
        CHECK(cube.points[0].normal == fixed_vector{-37837, 37837, 37837});
        CHECK(cube.points[7].normal == fixed_vector{37837, -37837, -37837});
    }

    TEST_CASE("the tables hold 65535 times each 512th's sine and cosine, as BP7 worked them out") {
        CHECK(sine_cosine_512ths(0).sin == 0);
        CHECK(sine_cosine_512ths(0).cos == 65535);
        CHECK(sine_cosine_512ths(1).sin == 804);
        CHECK(sine_cosine_512ths(1).cos == 65530);
        CHECK(sine_cosine_512ths(128).sin == 65535);
        CHECK(sine_cosine_512ths(128).cos == 0);
        CHECK(sine_cosine_512ths(-128).sin == -65535);
        CHECK(sine_cosine_512ths(-128).cos == 0);
        CHECK(sine_cosine_512ths(256).sin == 0);
        CHECK(sine_cosine_512ths(256).cos == -65535);
        CHECK(sine_cosine_512ths(511).sin == -804);
        CHECK(sine_cosine_512ths(511).cos == 65530);
        CHECK(sine_cosine_512ths(-511).sin == 804);
        CHECK(sine_cosine_512ths(-511).cos == 65530);
        CHECK_THROWS_AS(static_cast <void>(sine_cosine_512ths(512)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(sine_cosine_512ths(-512)), std::out_of_range);
    }

    TEST_CASE("turn_by_512ths is the turn by its angles' table entries") {
        CHECK(turn_by_512ths(5, 10, -5)
              == fixed_turn(sine_cosine_512ths(5), sine_cosine_512ths(10), sine_cosine_512ths(-5)));
        CHECK(turn_by_512ths(0, 0, 0)[0] == std::array <std::int32_t, 3>{65534, 0, 0});
    }

    TEST_CASE("the wobble moves each turned point and bends its normal by sines of the pass and its number") {
        fixed_point_object o = read_666_object(file_of(triangle_points, {{1, 2, 3}}));
        for (fixed_point_corner& p : o.points) {
            p.turned = {};
            p.turned_normal = {};
        }
        o.points[2].turned_normal = {60000, -60000, 7};
        wobble_fixed_point_object(o, 0);
        // the first point at a quarter turn, the second at a half, the third at three quarters
        CHECK(o.points[0].turned == fixed_vector{65535, 46340, 131070});
        CHECK(o.points[0].turned_normal == fixed_vector{16383, -16383, 0});
        CHECK(o.points[1].turned == fixed_vector{0, 0, 0});
        CHECK(o.points[2].turned == fixed_vector{-65535, -46340, -131070});
        // u is -65535/4 rounded toward 0, -16383
        CHECK(o.points[2].turned_normal == fixed_vector{43617, -43617, 7});
        o.points[0].turned = {};
        o.points[0].turned_normal = {60000, -60000, 0};
        wobble_fixed_point_object(o, 1);
        CHECK(o.points[0].turned == fixed_vector{46340, 25079, 92680});
        CHECK(o.points[0].turned_normal == fixed_vector{65535, -65535, 0});
        // the angles modulo 512: pass 9's point 1 at 704, 352 and 200
        o.points[0].turned = {};
        o.points[0].turned_normal = {};
        wobble_fixed_point_object(o, 9);
        CHECK(o.points[0].turned == fixed_vector{46340, -25079, 92680});
        CHECK(o.points[0].turned_normal == fixed_vector{10393, -10393, 0});
    }

    TEST_CASE("rotate_fixed_point_object turns each point, its normal and each face's normal") {
        fixed_point_object o = read_666_object(file_of(triangle_points, {{1, 2, 3}}));
        const fixed_matrix about_z = fixed_turn({0, 65535}, {0, 65535}, {65535, 0});
        rotate_fixed_point_object(o, about_z);
        CHECK(o.points[1].turned == fixed_vector{0, 65534, 0});
        CHECK(o.points[1].position == fixed_vector{one, 0, 0});
        CHECK(o.points[0].turned_normal == fixed_rotate(about_z, o.points[0].normal));
        CHECK(o.faces[0].turned_normal == fixed_vector{0, 0, 65534});
    }

    TEST_CASE("project_fixed_point_object shows a point at 128 times its x and y over its z + 40, its depth z/64") {
        fixed_point_object o = read_666_object(file_of(triangle_points, {{1, 2, 3}}));
        o.points[0].turned = {one, -one, 0};
        o.points[0].turned_normal = {one, -one, 0};
        o.points[1].turned = {0, 0, -64};
        o.points[1].turned_normal = {-65535, 65535, 0};
        // 512 times 128 is 2^32, of which IMUL kept the low 32 bits, 0
        o.points[2].turned = {512 * one, 0, 0};
        project_fixed_point_object(o, {});
        // 3.2 and -3.2, rounded toward 0
        CHECK(o.points[0].x == 163);
        CHECK(o.points[0].y == 97);
        CHECK(o.points[0].z == 0);
        CHECK(o.points[0].environment_x == 32767);
        CHECK(o.points[0].environment_y == 0xFFFF);
        CHECK(o.points[1].z == -1);
        CHECK(o.points[1].environment_x == 0);
        CHECK(o.points[1].environment_y == 32767);
        CHECK(o.points[2].x == 160);
        project_fixed_point_object(o, {.x = 0, .x_3d = -1024 * one});
        CHECK(o.points[2].x == -1638);
        // a point at the viewer's place traps
        o.points[0].turned = {0, 0, -40 * one};
        CHECK_THROWS_AS(project_fixed_point_object(o, {}), std::domain_error);
    }
}
