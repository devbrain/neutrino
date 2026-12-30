//
// The own 3D effects' views: perspective projection, the painter's order, face normals and the
// screen winding test.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <type_traits>
#include <vector>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/vector/vector.hh>
#include <gallery/view3d.hh>

namespace {
    using vec3 = euler::vec3 <float>;
    using point2 = euler::point2 <float>;

    bool is(const vec3& v, float x, float y, float z) {
        return v.x() == x && v.y() == y && v.z() == z;
    }

    // Found by argument-dependent lookup only, here outside the gallery's namespace: euler's
    // perspective, a projection matrix of four scalars, is a candidate too, and must not be taken.
    auto unqualified_perspective(const vec3& p, const demoscene::perspective_params& params) {
        return perspective(p, params);
    }
    static_assert(std::is_same_v <decltype(unqualified_perspective(vec3{}, demoscene::perspective_params{})),
                                  std::optional <demoscene::projected_point>>);
}

TEST_SUITE("demoscene::lib::view3d") {
    TEST_CASE("perspective: centre + (x, y) · focal / (z + camera), and the scale there") {
        const auto p = demoscene::perspective(vec3{10.0f, -20.0f, 100.0f}, {.focal = 200.0f, .camera = 100.0f});
        REQUIRE(p.has_value());
        CHECK(p->position == point2{170.0f, 80.0f});         // depth 200: scale 1
        CHECK(p->scale == 1.0f);

        const auto q = demoscene::perspective(vec3{8.0f, 6.0f, 30.0f},
                                              {.centre = {0.0f, 0.0f}, .focal = 120.0f, .camera = 10.0f});
        REQUIRE(q.has_value());
        CHECK(q->position == point2{24.0f, 18.0f});           // depth 40: scale 3
        CHECK(q->scale == 3.0f);

        // A point at depth -z away from a camera at z: the centre, at any focal
        const auto c = unqualified_perspective(vec3{0.0f, 0.0f, -220.0f}, {.focal = 240.0f, .camera = 440.0f});
        REQUIRE(c.has_value());
        CHECK(c->position == point2{160.0f, 100.0f});
    }

    TEST_CASE("perspective: a depth below min_depth is not projected, one at it is") {
        const demoscene::perspective_params view{.focal = 165.0f, .min_depth = 3.5f};
        CHECK_FALSE(demoscene::perspective(vec3{1.0f, 1.0f, 3.25f}, view).has_value());
        CHECK_FALSE(demoscene::perspective(vec3{1.0f, 1.0f, -50.0f}, view).has_value());
        const auto at_bound = demoscene::perspective(vec3{0.0f, 7.0f, 3.5f}, view);
        REQUIRE(at_bound.has_value());
        CHECK(at_bound->position == point2{160.0f, 100.0f + 7.0f * (165.0f / 3.5f)});
        // The camera counts toward the depth: 3 + 0.5 is at the bound
        CHECK(demoscene::perspective(vec3{0.0f, 0.0f, 3.0f}, {.camera = 0.5f, .min_depth = 3.5f}).has_value());
        CHECK_FALSE(demoscene::perspective(vec3{0.0f, 0.0f, 3.0f}, {.camera = 0.25f, .min_depth = 3.5f}).has_value());
    }

    TEST_CASE("back_to_front: the largest depth first") {
        const std::array <float, 4> depths{1.0f, 5.0f, -3.0f, 2.5f};
        CHECK(demoscene::back_to_front(depths) == std::vector <std::size_t>{1, 3, 0, 2});
        CHECK(demoscene::back_to_front(std::span <const float>{}).empty());
    }

    TEST_CASE("back_to_front: ties in std::sort's order, the order a sort of the depths' owners by them gives") {
        // Many equal depths, past the length at which std::sort leaves its insertion sort
        struct owner {
            std::size_t index;
            float depth;
        };
        std::vector <owner> owners;
        std::vector <float> depths;
        for (std::size_t i = 0; i < 100; ++i) {
            const auto depth = static_cast <float>((i * 37) % 7);
            owners.push_back({i, depth});
            depths.push_back(depth);
        }
        std::sort(owners.begin(), owners.end(), [](const owner& a, const owner& b) { return a.depth > b.depth; });
        std::vector <std::size_t> by_owner;
        for (const owner& o : owners) {
            by_owner.push_back(o.index);
        }
        const std::vector <std::size_t> order = demoscene::back_to_front(depths);
        CHECK(order == by_owner);
        for (std::size_t i = 1; i < order.size(); ++i) {
            CHECK(depths[order[i - 1]] >= depths[order[i]]);
        }
    }

    TEST_CASE("face_normal: the unit (b - a) × (c - a), its sign by the corners' order") {
        const vec3 a{0.0f, 0.0f, 0.0f};
        CHECK(is(demoscene::face_normal(a, vec3{1.0f, 0.0f, 0.0f}, vec3{0.0f, 1.0f, 0.0f}), 0.0f, 0.0f, 1.0f));
        CHECK(is(demoscene::face_normal(a, vec3{0.0f, 1.0f, 0.0f}, vec3{1.0f, 0.0f, 0.0f}), 0.0f, 0.0f, -1.0f));
        // Not at the origin and of another size, still of length 1
        CHECK(is(demoscene::face_normal(vec3{5.0f, 5.0f, 5.0f}, vec3{5.0f, 5.0f, 9.0f}, vec3{5.0f, 8.0f, 5.0f}),
                 -1.0f, 0.0f, 0.0f));
    }

    TEST_CASE("faces_viewer: clockwise on the screen, y down; the other winding and no area face away") {
        const point2 a{10.0f, 10.0f};
        const point2 right{20.0f, 10.0f};
        const point2 below{10.0f, 20.0f};
        CHECK(demoscene::faces_viewer(a, right, below));      // right, then down: clockwise as shown
        CHECK(demoscene::faces_viewer(right, below, a));
        CHECK_FALSE(demoscene::faces_viewer(a, below, right));
        CHECK_FALSE(demoscene::faces_viewer(a, right, point2{30.0f, 10.0f}));
        CHECK_FALSE(demoscene::faces_viewer(a, a, below));
    }
}
