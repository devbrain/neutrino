//
// Michael Abrash's X-Sharp: its rounded products, DOUBLE_TO_FIXED, the cosine table and CosSin,
// its transforms and rotations, a spotlight's direction, GENBALL's ball and the projection onto
// the screen.
//
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include <geometry/fixed16.hh>
#include <geometry/xsharp_object.hh>
#include <neutrino/geometry_types.hh>

#include "../harness.hh"

using namespace demoscene;

namespace {

constexpr std::int32_t one = 65536;

/// FNV-1a over @p values, each as its four bytes, low first, as the 386 stores them.
std::uint32_t hash_of(const std::vector <std::int32_t>& values) {
    std::vector <std::uint8_t> bytes;
    for (const std::int32_t v : values) {
        for (int shift = 0; shift < 32; shift += 8) {
            bytes.push_back(static_cast <std::uint8_t>(static_cast <std::uint32_t>(v) >> shift));
        }
    }
    return test::fnv1a(bytes);
}

} // namespace

TEST_SUITE("demoscene::lib::xsharp_object") {
    TEST_CASE("FixedMul rounds its product to the nearest, halves up") {
        CHECK(fixed_multiply_rounded(32768, 1) == 1);
        CHECK(fixed_multiply_rounded(32767, 1) == 0);
        CHECK(fixed_multiply_rounded(-32768, 1) == 0);
        CHECK(fixed_multiply_rounded(-32769, 1) == -1);
        CHECK(fixed_multiply_rounded(3 * one, -one / 2) == -3 * one / 2);
        CHECK(fixed_multiply(32768, 1) == 0);           // where the truncating product differs
    }

    TEST_CASE("DOUBLE_TO_FIXED adds a half and truncates toward 0, so a negative value is not rounded") {
        CHECK(xsharp::to_fixed(1.0) == one);
        CHECK(xsharp::to_fixed(-1.0) == -one + 1);
        CHECK(xsharp::to_fixed(0.5) == one / 2);
        CHECK(xsharp::to_fixed(0.1) == 6554);
        CHECK(xsharp::to_fixed(-320.0) == -20971519);
        CHECK(xsharp::to_fixed(-15000.0) == -983039999);
        CHECK(xsharp::to_fixed(15000.0) == 983040000);
        // as x86 converts: no number, or one past 32 bits, is the lowest
        CHECK(xsharp::to_fixed(40000.0) == std::numeric_limits <std::int32_t>::min());
        CHECK(xsharp::to_fixed(std::numeric_limits <double>::quiet_NaN()) == std::numeric_limits <std::int32_t>::min());
    }

    TEST_CASE("the cosines are COSTABLE.INC's, and CosSin reads them in each quadrant") {
        std::vector <std::int32_t> cosines;
        for (int a = 0; a <= 900; ++a) {
            cosines.push_back(xsharp::cos_sin(a).cos);
        }
        // FNV-1a over COSTABLE.INC's 901 entries, low byte first
        CHECK(hash_of(cosines) == 0xc1b06d3b);
        CHECK(cosines[3] == 65535);
        CHECK(cosines[899] == 114);
        for (const auto& [angle, sine, cosine] : std::vector <std::array <std::int32_t, 3>>{
                 {0, 0, one}, {900, one, 0}, {1800, 0, -one}, {2700, -one, 0}, {3600, 0, one}, {-900, -one, 0},
                 {7200, 0, one}, {65535, -cosines[899], cosines[1]}, {300, cosines[600], cosines[300]},
                 {1200, cosines[300], -cosines[600]}, {2100, -cosines[600], -cosines[300]},
                 {3000, -cosines[300], cosines[600]}}) {
            CAPTURE(angle);
            const fixed_angle a = xsharp::cos_sin(angle);
            CHECK(a.sin == sine);
            CHECK(a.cos == cosine);
        }
    }

    TEST_CASE("XformVec and ConcatXforms sum rounded products and add the translation") {
        const xsharp::transform m{{{one / 2, 0, 0, 3 * one}, {0, one, 0, 0}, {0, 0, -one, -300 * one}}};
        CHECK(xsharp::transform_point(m, {1, 2 * one, one}) == fixed_vector{1 + 3 * one, 2 * one, -301 * one});
        CHECK(xsharp::transform_point(xsharp::identity, {5, -7, 9}) == fixed_vector{5, -7, 9});
        const xsharp::transform twice = xsharp::concat(m, m);
        CHECK(twice[0][0] == one / 4);
        CHECK(twice[0][3] == 3 * one / 2 + 3 * one);
        CHECK(twice[2][2] == one);
        CHECK(twice[2][3] == 300 * one - 300 * one);
        CHECK(xsharp::concat(xsharp::identity, m) == m);
    }

    TEST_CASE("AppendRotationX, Y and Z turn the rows they change, the translation kept") {
        xsharp::transform x = xsharp::identity;
        x[1][3] = 7;
        xsharp::rotate_x(x, 900);
        CHECK(x == xsharp::transform{{{one, 0, 0, 0}, {0, 0, -one, 7}, {0, one, 0, 0}}});
        xsharp::transform y = xsharp::identity;
        xsharp::rotate_y(y, 900);
        CHECK(y == xsharp::transform{{{0, 0, one, 0}, {0, one, 0, 0}, {-one, 0, 0, 0}}});
        xsharp::transform z = xsharp::identity;
        xsharp::rotate_z(z, 900);
        CHECK(z == xsharp::transform{{{0, -one, 0, 0}, {one, 0, 0, 0}, {0, 0, one, 0}}});
        // a degree: the products rounded
        xsharp::transform small = xsharp::identity;
        xsharp::rotate_y(small, 10);
        const fixed_angle a = xsharp::cos_sin(10);
        CHECK(small[0][0] == a.cos);
        CHECK(small[0][2] == a.sin);
        CHECK(small[2][0] == -a.sin);
    }

    TEST_CASE("GENBALL's ball for 25 and 6 is BALVERT0.INC's") {
        const xsharp::mesh ball = xsharp::ball(25, 6);
        REQUIRE(ball.vertices.size() == 134);
        REQUIRE(ball.faces.size() == 72);
        CHECK(ball.real_vertices == 64);
        std::vector <std::int32_t> coordinates;
        for (const fixed_vector& v : ball.vertices) {
            coordinates.insert(coordinates.end(), {v.x, v.y, v.z});
        }
        std::vector <std::int32_t> faces;
        for (const xsharp::face& f : ball.faces) {
            faces.push_back(f.normal_end);
            for (int k = 0; k < f.corners; ++k) {
                faces.push_back(f.corner[static_cast <std::size_t>(k)]);
            }
        }
        // FNV-1a over BALVERT0.INC's vertices, x, y and z each, and its faces, the normal's end
        // first, low byte first
        CHECK(hash_of(coordinates) == 0xcd1a1d1f);
        CHECK(hash_of(faces) == 0xcf41fc65);
        CHECK(ball.vertices[0] == fixed_vector{0, 1638400, 0});
        CHECK(ball.vertices[1] == fixed_vector{-819199, 1418896, 0});
        CHECK(ball.vertices[61] == fixed_vector{0, -1638399, 0});
        CHECK(ball.vertices[62] == fixed_vector{-13018, 1702535, 3488});
        CHECK(ball.faces[0].corners == 3);
        CHECK(ball.faces[12].corners == 4);
        CHECK(ball.faces[71].normal_end == 133);
    }

    TEST_CASE("an object's vertices are transformed into view space and the projected ones shown") {
        xsharp::object o;
        o.mesh.vertices = {{25 * one, 10 * one, 0}, {0, 0, 0}, {-7 * one - 123, 3 * one, 220 * one}, {0, 0, one}};
        o.mesh.real_vertices = 3;
        o.to_world[2][3] = -300 * one;
        xsharp::transform_and_project(o, xsharp::identity);
        REQUIRE(o.in_view.size() == 4);
        REQUIRE(o.on_screen.size() == 3);
        CHECK(o.in_view[3] == fixed_vector{0, 0, -299 * one});
        CHECK(o.to_view == o.to_world);
        CHECK(o.on_screen[0] == neutrino::point{187, 109});
        CHECK(o.on_screen[1] == neutrino::point{160, 120});
        CHECK(o.on_screen[2] == neutrino::point{132, 108});
        // the world-to-view transform applied after the object's to-world: the world moved 100
        // nearer
        xsharp::transform nearer = xsharp::identity;
        nearer[2][3] = 100 * one;
        xsharp::transform_and_project(o, nearer);
        CHECK(o.to_view[2][3] == -200 * one);
        CHECK(o.on_screen[1] == neutrino::point{160, 120});
        // a vertex at the eye
        o.mesh.vertices[0] = {one, 0, 300 * one};
        CHECK_THROWS_AS(xsharp::transform_and_project(o, xsharp::identity), std::domain_error);
        // more vertices projected than there are
        o.mesh.real_vertices = 5;
        CHECK_THROWS_AS(xsharp::transform_and_project(o, xsharp::identity), std::invalid_argument);
    }

    TEST_CASE("a spotlight's direction is made length 1, taken into view space and reversed") {
        // DEMO1's spot 0: each of (−1, −1, −1) over √3 is −0.57735 · 65536 + 0.5, −37836 toward 0
        const fixed_vector rays{xsharp::to_fixed(-1), xsharp::to_fixed(-1), xsharp::to_fixed(-1)};
        CHECK(xsharp::spot_direction(rays, xsharp::identity) == fixed_vector{37836, 37836, 37836});
        // along x, then the view moved 5 along z: the translation is added before the reversal
        xsharp::transform moved = xsharp::identity;
        moved[2][3] = 5 * one;
        CHECK(xsharp::spot_direction({3 * one, 0, 0}, moved) == fixed_vector{-one, 0, -5 * one});
        CHECK_THROWS_AS((void) xsharp::spot_direction({0, 0, 0}, xsharp::identity), std::invalid_argument);
    }

    TEST_CASE("a ball needs a radius and two bands at least") {
        CHECK(xsharp::ball(25, 2).faces.size() == 8);
        CHECK_THROWS_AS((void) xsharp::ball(25, 1), std::invalid_argument);
        CHECK_THROWS_AS((void) xsharp::ball(0, 6), std::invalid_argument);
    }
}
