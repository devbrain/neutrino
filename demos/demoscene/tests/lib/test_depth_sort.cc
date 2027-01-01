//
// The depth sort Bas van Gaalen's u_3d and Gardhage's RETRO share: Hoare's quicksort on the
// middle pivot, and faces by their mean depth.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include <geometry/depth_sort.hh>
#include <geometry/meshes.hh>

namespace {

std::vector <demoscene::face_depth> numbered(const std::array <int, 6>& depths) {
    std::vector <demoscene::face_depth> faces;
    for (std::size_t n = 0; n < depths.size(); ++n) {
        faces.push_back({depths[n], n});
    }
    return faces;
}

bool shallower(const demoscene::face_depth& a, const demoscene::face_depth& b) {
    return a.depth < b.depth;
}

template <std::size_t Corners>
bool corners_in_range(const demoscene::mesh <Corners>& m) {
    return std::ranges::all_of(m.faces, [&m](const auto& f) {
        return std::ranges::all_of(f, [&m](std::size_t c) { return c < m.points.size(); });
    });
}

} // namespace

TEST_SUITE("demoscene::lib::depth_sort") {
    TEST_CASE("equal depths come out where u_3d's quicksort leaves them") {
        // Run in DOSBox: the unit's quicksort on these depths, faces numbered from 0
        constexpr std::array <std::array <int, 6>, 3> tied{{
            {1, 1, 2, 1, 1, 2}, {2, 1, 1, 2, 1, 1}, {1, 2, 1, 1, 2, 1}}};
        constexpr std::array <std::array <std::size_t, 6>, 3> tied_order{{
            {4, 3, 0, 1, 5, 2}, {4, 5, 2, 1, 0, 3}, {3, 5, 2, 0, 4, 1}}};
        for (std::size_t t = 0; t < tied.size(); ++t) {
            CAPTURE(t);
            std::vector <demoscene::face_depth> faces = numbered(tied[t]);
            demoscene::hoare_sort(faces.begin(), faces.end(), shallower);
            for (std::size_t n = 0; n < faces.size(); ++n) {
                CAPTURE(n);
                CHECK(faces[n].face == tied_order[t][n]);
            }
            // Nor is it a stable sort's order
            std::vector <demoscene::face_depth> stable = numbered(tied[t]);
            std::ranges::stable_sort(stable, shallower);
            CHECK_FALSE(std::ranges::equal(faces, stable, {}, &demoscene::face_depth::face,
                                           &demoscene::face_depth::face));
        }
    }

    TEST_CASE("hoare_sort sorts by any order, empty and single ranges untouched") {
        std::vector <int> v{5, -3, 9, 0, 9, 2, -7, 4};
        demoscene::hoare_sort(v.begin(), v.end(), [](int a, int b) { return a > b; });    // RETRO's, far first
        CHECK(v == std::vector <int>{9, 9, 5, 4, 2, 0, -3, -7});
        demoscene::hoare_sort(v.begin(), v.end(), [](int a, int b) { return a < b; });
        CHECK(v == std::vector <int>{-7, -3, 0, 2, 4, 5, 9, 9});
        std::vector <int> none;
        demoscene::hoare_sort(none.begin(), none.end(), [](int a, int b) { return a < b; });
        CHECK(none.empty());
        std::array <int, 1> one{42};
        demoscene::hoare_sort(one.begin(), one.end(), [](int a, int b) { return a < b; });
        CHECK(one[0] == 42);
        std::array <int, 2> two{2, 1};
        demoscene::hoare_sort(two.begin(), two.end(), [](int a, int b) { return a < b; });
        CHECK(two == std::array <int, 2>{1, 2});
    }

    TEST_CASE("sort_faces takes each face's mean depth, truncated, of any corner count") {
        constexpr std::array <int, 4> z{-7, 2, 10, 3};
        constexpr std::array <std::array <std::size_t, 3>, 2> triangles{{{0, 1, 3}, {1, 2, 3}}};
        const std::vector <demoscene::face_depth> t = demoscene::sort_faces(triangles, z);
        REQUIRE(t.size() == 2);
        CHECK(t[0].face == 0);
        CHECK(t[0].depth == -2 / 3);                        // -2 / 3 truncates to 0, as Pascal's div
        CHECK(t[1].face == 1);
        CHECK(t[1].depth == 5);
        constexpr std::array <std::array <std::size_t, 4>, 1> quad{{{0, 1, 2, 3}}};
        CHECK(demoscene::sort_faces(quad, z)[0].depth == 8 / 4);
        constexpr std::array <std::array <std::size_t, 3>, 0> no_faces{};
        CHECK(demoscene::sort_faces(no_faces, z).empty());
        constexpr std::array <std::array <std::size_t, 3>, 1> past{{{0, 1, 4}}};
        CHECK_THROWS_AS((void)demoscene::sort_faces(past, z), std::out_of_range);
    }

    TEST_CASE("the shared meshes' faces name their own points") {
        CHECK(demoscene::cube_60.points.size() == 8);
        CHECK(demoscene::cube_60.faces.size() == 6);
        CHECK(demoscene::hexagon_ring.points.size() == 12);
        CHECK(demoscene::hexagon_ring.faces.size() == 8);
        CHECK(demoscene::letters_l4a.points.size() == 28);
        CHECK(demoscene::letters_l4a.faces.size() == 9);
        CHECK(demoscene::triangulated_cube_20.points.size() == 8);
        CHECK(demoscene::triangulated_cube_20.faces.size() == 12);
        CHECK(corners_in_range(demoscene::cube_60));
        CHECK(corners_in_range(demoscene::hexagon_ring));
        CHECK(corners_in_range(demoscene::letters_l4a));
        CHECK(corners_in_range(demoscene::triangulated_cube_20));
    }
}
