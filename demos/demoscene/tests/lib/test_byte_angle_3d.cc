//
// Bas van Gaalen's integer 3D: the u_3d and THREEDEE tables, the turns, the projection and the
// facing test, against what the units and programs did.
//
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include <geometry/byte_angle_3d.hh>
#include <geometry/depth_sort.hh>

namespace {

/// A frame's corners and sorted faces as 3D_FCUBE had them: its x, y and z angles, the corners on
/// the screen with their depths, and the faces' depths and numbers far to near, from 0.
struct fcube_geometry {
    std::uint8_t phix, phiy, phiz;
    std::array <int, 8> xp, yp, z;
    std::array <int, 6> polyz, pind;
};

// Frames 1, 77 and 200 of the DOSBox run
constexpr std::array <fcube_geometry, 3> fcube_geometries{{
    {0, 0, 0, {178, 182, 138, 142, 178, 182, 138, 142}, {118, 122, 122, 118, 82, 78, 78, 82},
     {-20, 20, 20, -20, -20, 20, 20, -20}, {-20, 0, 0, 0, 0, 20}, {1, 3, 4, 0, 2, 5}},
    {152, 228, 104, {126, 149, 173, 150, 149, 167, 193, 172}, {100, 125, 129, 99, 75, 100, 100, 71},
     {2, -14, 16, 32, -16, -32, -2, 14}, {-15, -9, -8, 8, 9, 15}, {0, 3, 5, 1, 2, 4}},
    {142, 85, 114, {179, 145, 129, 160, 192, 160, 144, 171}, {124, 107, 109, 125, 90, 70, 79, 95},
     {15, 30, -3, -18, 3, 18, -15, -30}, {-16, -7, -6, 6, 7, 16}, {4, 1, 3, 2, 5, 0}},
}};

// 3D_FCUBE's corners and faces
constexpr std::array <std::array <int, 3>, 8> fcube_points{{
    {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20},
    {-20, 20, -20}, {-20, 20, 20}, {20, 20, 20}, {20, 20, -20}}};
constexpr std::array <std::array <std::size_t, 4>, 6> fcube_faces{{
    {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};

/// The turn the programs that carry u_3d's code write out, by tables @p c and @p s.
euler::vec3i written_out_turn(const std::array <int, 3>& p, demoscene::byte_angles a, const demoscene::trig_table& c,
                              const demoscene::trig_table& s) {
    const int i = (c[a.y] * p[0] - s[a.y] * p[2]) / 128;
    const int j = (c[a.z] * p[1] - s[a.z] * i) / 128;
    const int k = (c[a.y] * p[2] + s[a.y] * p[0]) / 128;
    return {(c[a.z] * i + s[a.z] * p[1]) / 128, (c[a.x] * j + s[a.x] * k) / 128, (c[a.x] * k - s[a.x] * j) / 128};
}

} // namespace

TEST_SUITE("demoscene::lib::byte_angle_3d") {
    TEST_CASE("the u_3d tables are the sine and cosine in 128ths, each the nearest") {
        constexpr std::array <std::size_t, 8> at{0, 1, 32, 64, 96, 128, 192, 255};
        constexpr std::array <int, 8> cosines{128, 128, 91, 0, -91, -128, 0, 128};
        constexpr std::array <int, 8> sines{0, 3, 91, 128, 91, 0, -128, -3};
        for (std::size_t i = 0; i < at.size(); ++i) {
            CAPTURE(at[i]);
            CHECK(demoscene::sine_table_128()[at[i]] == sines[i]);
            CHECK(demoscene::cosine_table_128()[at[i]] == cosines[i]);
            // u_3d's own: its ctab and stab, both negated
            CHECK(demoscene::negated_trig_tables().cosine[at[i]] == -cosines[i]);
            CHECK(demoscene::negated_trig_tables().sine[at[i]] == -sines[i]);
            // THREEDEE's: the sine, the cosine negated
            CHECK(demoscene::negated_cosine_tables().sine[at[i]] == sines[i]);
            CHECK(demoscene::negated_cosine_tables().cosine[at[i]] == -cosines[i]);
        }
        // Every entry the nearest whole number; no step of π/128 gives a half, so the rounding of
        // halves, which test_sine_table checks, does not show here
        for (std::size_t i = 0; i < 256; ++i) {
            CAPTURE(i);
            const double s = std::sin(static_cast <double>(i) * std::numbers::pi / 128) * 128;
            CHECK(demoscene::sine_table_128()[i] == static_cast <int>(std::lround(s)));
            CHECK(demoscene::negated(demoscene::sine_table_128())[i] == -demoscene::sine_table_128()[i]);
        }
    }

    TEST_CASE("the wrapped cosine is the sine three quarters on, a step late from step 63") {
        const demoscene::trig_table& sine = demoscene::sine_table_128();
        const auto cos_at = [&sine](std::size_t i) {
            return demoscene::wrapped_cosine(sine, static_cast <std::uint8_t>(i));
        };
        for (std::size_t i = 0; i < 63; ++i) {
            CAPTURE(i);
            CHECK(cos_at(i) == sine[i + 192]);
            CHECK(cos_at(i) == -demoscene::cosine_table_128()[i]);
        }
        for (std::size_t i = 63; i < 256; ++i) {
            CAPTURE(i);
            CHECK(cos_at(i) == sine[i - 63]);
        }
        CHECK(demoscene::wrapped_cosine(sine, 63) == 0);                 // the turn's is -3
        CHECK(demoscene::wrapped_cosine(sine, 64) == 3);                 // the turn's is 0
        for (std::size_t i = 0; i < 256; ++i) {
            CAPTURE(i);
            CHECK(demoscene::wrapped_cosine_tables().sine[i] == sine[i]);
            CHECK(demoscene::wrapped_cosine_tables().cosine[i] == cos_at(i));
        }
    }

    TEST_CASE("u_3d turns and projects 3D_FCUBE's corners as the unit did") {
        for (const fcube_geometry& g : fcube_geometries) {
            CAPTURE(static_cast <int>(g.phix));
            for (std::size_t n = 0; n < fcube_points.size(); ++n) {
                CAPTURE(n);
                const auto& [px, py, pz] = fcube_points[n];
                const euler::vec3i r = demoscene::rotate_by_tables({px, py, pz}, {g.phix, g.phiy, g.phiz},
                                                                   demoscene::negated_trig_tables());
                const neutrino::point s = demoscene::perspective_project(r, demoscene::eye_distance, {160, 100});
                CHECK(s.x == g.xp[n]);
                CHECK(s.y == g.yp[n]);
                CHECK(r.z() == g.z[n]);
                CHECK(demoscene::perspective_project(r) == neutrino::point{g.xp[n] - 160, g.yp[n] - 100});
            }
        }
        // The unit's tables' signs cancel: angle 0 leaves a point where it is
        CHECK(demoscene::rotate_by_tables({7, -11, 13}, {}, demoscene::negated_trig_tables())
              == euler::vec3i{7, -11, 13});
        // A point at the eye's distance: (-1, -1), from the centre
        CHECK(demoscene::perspective_project({5, 5, demoscene::eye_distance}) == neutrino::point{-1, -1});
        CHECK(demoscene::perspective_project({5, 5, 150}, 150, {160, 100}) == neutrino::point{159, 99});
        CHECK(demoscene::perspective_project({30, -20, 50}, 150) == neutrino::point{30 * 150 / -100, -20 * 150 / -100});
    }

    TEST_CASE("rotate_by_tables turns each axis in u_3d's order, dividing at each stage") {
        const demoscene::trig_tables& t = demoscene::negated_cosine_tables();
        constexpr std::array <demoscene::byte_angles, 5> angles{{
            {0, 0, 0}, {3, 0, 0}, {0, 77, 0}, {0, 0, 200}, {152, 228, 104}}};
        constexpr std::array <std::array <int, 3>, 4> points{{{30, 0, 0}, {0, -30, 0}, {0, 0, 30}, {-40, 40, 17}}};
        for (const demoscene::byte_angles& a : angles) {
            for (const auto& p : points) {
                CAPTURE(static_cast <int>(a.x));
                CAPTURE(static_cast <int>(a.y));
                CAPTURE(static_cast <int>(a.z));
                CAPTURE(p[0]);
                CHECK(demoscene::rotate_by_tables({p[0], p[1], p[2]}, a, t)
                      == written_out_turn(p, a, t.cosine, t.sine));
                const demoscene::trig_tables& w = demoscene::wrapped_cosine_tables();
                CHECK(demoscene::rotate_by_tables({p[0], p[1], p[2]}, a, w)
                      == written_out_turn(p, a, w.cosine, w.sine));
            }
        }
        // THREEDEE's cosine at angle 0 is -128, so a stage at angle 0 negates and each coordinate
        // passes two: about y by 32 steps, x goes to -91·30 / 128 = -21, then the z stage negates it
        CHECK(demoscene::rotate_by_tables({30, 0, 0}, {0, 32, 0}, t) == euler::vec3i{21, 0, -21});
        CHECK(demoscene::rotate_by_tables({1, 1, 1}, {}, t) == euler::vec3i{1, 1, 1});
    }

    TEST_CASE("u_3d's rrotate turns in reals over 255 steps of a turn") {
        const euler::vec3d still = demoscene::rotate_in_reals({3.0, -4.0, 5.0}, {});
        CHECK(still.x() == 3.0);
        CHECK(still.y() == -4.0);
        CHECK(still.z() == 5.0);
        const euler::vec3d whole = demoscene::rotate_in_reals({3.0, -4.0, 5.0}, {255, 255, 255});
        CHECK(whole.x() == doctest::Approx(3.0));
        CHECK(whole.y() == doctest::Approx(-4.0));
        CHECK(whole.z() == doctest::Approx(5.0));
        // About y: (cos a, 0, sin a)
        const double a = 64 * 2 * std::numbers::pi / 255;
        const euler::vec3d y = demoscene::rotate_in_reals({1.0, 0.0, 0.0}, {0, 64, 0});
        CHECK(y.x() == std::cos(a));
        CHECK(y.y() == 0.0);
        CHECK(y.z() == std::sin(a));
        // About x: y' = cos·y, z' = -sin·y
        const euler::vec3d x = demoscene::rotate_in_reals({0.0, 1.0, 0.0}, {64, 0, 0});
        CHECK(x.y() == std::cos(a));
        CHECK(x.z() == -std::sin(a));
        // About z: x' = sin·y, y' = cos·y
        const euler::vec3d z = demoscene::rotate_in_reals({0.0, 1.0, 0.0}, {0, 0, 64});
        CHECK(z.x() == std::sin(a));
        CHECK(z.y() == std::cos(a));
    }

    TEST_CASE("a face faces the viewer where u_3d's checkfront, in Pascal's 16 bits, is false") {
        CHECK_FALSE(demoscene::faces_front({0, 0}, {0, 10}, {10, 0}));
        CHECK(demoscene::faces_front({0, 0}, {10, 0}, {0, 10}));
        CHECK(demoscene::faces_front({0, 0}, {10, 10}, {20, 20}));            // a line: 0
        CHECK_FALSE(demoscene::faces_front({0, 0}, {200, 0}, {0, 200}));      // -40000, 25536 in 16 bits
    }

    TEST_CASE("3D_FCUBE's faces sort by their mean depth as u_3d's quicksort sorted them") {
        for (const fcube_geometry& g : fcube_geometries) {
            CAPTURE(static_cast <int>(g.phix));
            const std::vector <demoscene::face_depth> order = demoscene::sort_faces(fcube_faces, g.z);
            REQUIRE(order.size() == 6);
            for (std::size_t n = 0; n < order.size(); ++n) {
                CAPTURE(n);
                CHECK(order[n].depth == g.polyz[n]);
                CHECK(order[n].face == static_cast <std::size_t>(g.pind[n]));
            }
        }
    }
}
